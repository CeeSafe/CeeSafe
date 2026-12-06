// SPDX-License-Identifier: MIT
// Call video (ADR 0279): the front camera encoded as H.264 by MediaCodec, and the other side's H.264 decoded by
// MediaCodec onto a SurfaceView under the activity's window, with the camera's preview on another. Camera2's frames
// come through an ImageReader (YUV 4:2:0), are turned upright (portrait, as the MAUI app sends) and fed to the encoder;
// its output, Annex B with the codec's SPS and PPS before each keyframe, waits for the program in a queue of eight.
// The SurfaceViews sit behind the window (the preview over the remote video): the window is made translucent, and the
// program leaves their rectangles transparent. CAMERA is asked first by Picker (dialog kind 15). One call at a time.
// Up to four remote streams (ADR 0317), each with its own decoder, thread and SurfaceView (Remote); stream 0 is
// ADR 0279's one remote video.
package org.ceesafe.window;

import android.app.Activity;
import android.content.Context;
import android.graphics.ImageFormat;
import android.graphics.PixelFormat;
import android.hardware.camera2.CameraCaptureSession;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraDevice;
import android.hardware.camera2.CameraManager;
import android.hardware.camera2.CaptureRequest;
import android.hardware.camera2.params.StreamConfigurationMap;
import android.media.Image;
import android.media.ImageReader;
import android.media.MediaCodec;
import android.media.MediaCodecInfo;
import android.media.MediaFormat;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.util.Range;
import android.util.Size;
import android.view.Gravity;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import java.nio.ByteBuffer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

final class CallVideo {
    private CallVideo() {}

    private static final Object lock = new Object();
    private static volatile boolean running;
    private static volatile boolean cameraOn = true;
    private static Activity activity;
    private static int fps = 30, bitrate = 1500000;
    private static boolean front = true;

    // The camera and the encoder.
    private static HandlerThread cameraThread;
    private static Handler cameraHandler;
    private static CameraDevice camera;
    private static CameraCaptureSession session;
    private static ImageReader reader;
    private static int sensorRotation;
    private static int sourceWidth, sourceHeight;
    private static MediaCodec encoder;
    private static int encodeWidth, encodeHeight;
    private static boolean semiPlanar;
    private static byte[] frame, ys, us, vs;
    private static Thread drain;
    private static byte[] parameterSets;
    private static final ArrayDeque<byte[]> frames = new ArrayDeque<>();
    private static final ArrayDeque<long[]> frameMeta = new ArrayDeque<>();
    private static volatile boolean wantKey;

    // The other side's video and the preview.
    private static SurfaceView previewView;
    private static volatile Surface previewSurface;
    /** The remote streams (ADR 0317), each made at its first use; stream 0 is ADR 0279's remote video. */
    static final int STREAMS = 4;
    private static final Remote[] remotes = new Remote[STREAMS];
    private static boolean translucent;
    /** The views' parent: it keeps the system from cutting the window away over them (see `place`). */
    private static FrameLayout holder;
    /** The fill's scale at most this over the fit's: 60% of the picture kept across. */
    private static final double MOST_CROP = 1.6667;

    /** Starts the front camera and its encoder; false when the camera or the encoder cannot be had. */
    static boolean start(Context context, int width, int height, int framesPerSecond, int bitsPerSecond,
                         boolean frontCamera) {
        stop();
        if (!(context instanceof Activity)) {
            return false;
        }
        activity = (Activity) context;
        fps = framesPerSecond > 0 ? framesPerSecond : 30;
        bitrate = bitsPerSecond > 0 ? bitsPerSecond : 1500000;
        front = frontCamera;
        cameraOn = true;
        wantKey = true;
        try {
            CameraManager manager = (CameraManager) context.getSystemService(Context.CAMERA_SERVICE);
            String id = null;
            for (String c : manager.getCameraIdList()) {
                Integer facing = manager.getCameraCharacteristics(c).get(CameraCharacteristics.LENS_FACING);
                int want = front ? CameraCharacteristics.LENS_FACING_FRONT : CameraCharacteristics.LENS_FACING_BACK;
                if (facing != null && facing == want) {
                    id = c;
                    break;
                }
            }
            if (id == null) {
                String[] all = manager.getCameraIdList();
                if (all.length == 0) {
                    return false;
                }
                id = all[0];
            }
            CameraCharacteristics characteristics = manager.getCameraCharacteristics(id);
            Integer orientation = characteristics.get(CameraCharacteristics.SENSOR_ORIENTATION);
            sensorRotation = orientation != null ? orientation : 0;
            StreamConfigurationMap map = characteristics.get(CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP);
            // The camera's frames: its whole view (4:3, the owner's choice) nearest the asked long side by three
            // quarters of it; else the size nearest the asked one.
            int longSide = Math.max(width, height), shortSide = Math.min(width, height);
            Size best = null;
            if (map != null) {
                int wholeShort = longSide * 3 / 4;
                for (Size s : map.getOutputSizes(ImageFormat.YUV_420_888)) {
                    if (s.getWidth() * 3 == s.getHeight() * 4 && (best == null
                            || Math.abs(s.getWidth() - longSide) < Math.abs(best.getWidth() - longSide))) {
                        best = s;
                    }
                }
                if (best != null && Math.abs(best.getWidth() - longSide) > longSide / 4) {
                    best = null;
                }
                if (best == null) {
                    for (Size s : map.getOutputSizes(ImageFormat.YUV_420_888)) {
                        if (best == null || Math.abs(s.getWidth() - longSide) + Math.abs(s.getHeight() - shortSide)
                                < Math.abs(best.getWidth() - longSide) + Math.abs(best.getHeight() - shortSide)) {
                            best = s;
                        }
                    }
                }
            }
            if (best == null) {
                return false;
            }
            sourceWidth = best.getWidth();
            sourceHeight = best.getHeight();
            boolean turned = sensorRotation == 90 || sensorRotation == 270;
            encodeWidth = turned ? sourceHeight : sourceWidth;
            encodeHeight = turned ? sourceWidth : sourceHeight;
            if (!startEncoder()) {
                stop();
                return false;
            }
            running = true;
            cameraThread = new HandlerThread("ceesafe-call-video");
            cameraThread.start();
            cameraHandler = new Handler(cameraThread.getLooper());
            reader = ImageReader.newInstance(sourceWidth, sourceHeight, ImageFormat.YUV_420_888, 3);
            reader.setOnImageAvailableListener(r -> {
                Image image = null;
                try {
                    image = r.acquireLatestImage();
                    if (image != null && running && cameraOn) {
                        encode(image);
                    }
                } catch (Throwable ignored) {
                } finally {
                    if (image != null) {
                        image.close();
                    }
                }
            }, cameraHandler);
            final String cameraId = id;
            manager.openCamera(cameraId, new CameraDevice.StateCallback() {
                @Override public void onOpened(CameraDevice device) {
                    if (!running) {
                        device.close();
                        return;
                    }
                    camera = device;
                    openSession();
                }
                @Override public void onDisconnected(CameraDevice device) {
                    device.close();
                    camera = null;
                }
                @Override public void onError(CameraDevice device, int error) {
                    device.close();
                    camera = null;
                }
            }, cameraHandler);
            return true;
        } catch (Throwable t) {
            stop();
            return false;
        }
    }

    /** The capture session: the encoder's reader, and the preview's surface once it exists. On the camera thread. */
    private static void openSession() {
        CameraDevice device = camera;
        if (device == null || !running) {
            return;
        }
        try {
            if (session != null) {
                session.close();
                session = null;
            }
            List<Surface> outputs = new ArrayList<>();
            outputs.add(reader.getSurface());
            Surface preview = previewSurface;
            if (preview != null && preview.isValid()) {
                outputs.add(preview);
            }
            device.createCaptureSession(outputs, new CameraCaptureSession.StateCallback() {
                @Override public void onConfigured(CameraCaptureSession s) {
                    if (!running) {
                        s.close();
                        return;
                    }
                    session = s;
                    try {
                        CaptureRequest.Builder request = device.createCaptureRequest(CameraDevice.TEMPLATE_RECORD);
                        for (Surface o : outputs) {
                            request.addTarget(o);
                        }
                        request.set(CaptureRequest.CONTROL_AE_TARGET_FPS_RANGE, new Range<>(Math.min(15, fps), fps));
                        s.setRepeatingRequest(request.build(), null, cameraHandler);
                    } catch (Throwable ignored) {
                    }
                }
                @Override public void onConfigureFailed(CameraCaptureSession s) {}
            }, cameraHandler);
        } catch (Throwable ignored) {
        }
    }

    /** H.264 Constrained Baseline, portrait, in real time; YUV 4:2:0 from the program's buffers. */
    private static boolean startEncoder() {
        try {
            encoder = MediaCodec.createEncoderByType("video/avc");
            MediaCodecInfo.CodecCapabilities caps = encoder.getCodecInfo().getCapabilitiesForType("video/avc");
            int color = -1;
            for (int c : caps.colorFormats) {
                if (c == MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420SemiPlanar && color == -1) {
                    color = c;
                }
            }
            for (int c : caps.colorFormats) {
                if (c == MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Planar && color == -1) {
                    color = c;
                }
            }
            if (color == -1) {
                color = MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Flexible;
            }
            semiPlanar = color != MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Planar;
            MediaFormat format = MediaFormat.createVideoFormat("video/avc", encodeWidth, encodeHeight);
            format.setInteger(MediaFormat.KEY_COLOR_FORMAT, color);
            format.setInteger(MediaFormat.KEY_BIT_RATE, bitrate);
            format.setInteger(MediaFormat.KEY_FRAME_RATE, fps);
            format.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 10);
            format.setInteger(MediaFormat.KEY_PROFILE, MediaCodecInfo.CodecProfileLevel.AVCProfileBaseline);
            // Level 3.1 holds 3600 macroblocks a frame (720 by 1280); the camera's whole view (960 by 1280) needs 4.
            int macroblocks = ((encodeWidth + 15) / 16) * ((encodeHeight + 15) / 16);
            format.setInteger(MediaFormat.KEY_LEVEL, macroblocks > 3600 ? MediaCodecInfo.CodecProfileLevel.AVCLevel4
                    : MediaCodecInfo.CodecProfileLevel.AVCLevel31);
            if (caps.getEncoderCapabilities().isBitrateModeSupported(
                    MediaCodecInfo.EncoderCapabilities.BITRATE_MODE_CBR)) {
                format.setInteger(MediaFormat.KEY_BITRATE_MODE, MediaCodecInfo.EncoderCapabilities.BITRATE_MODE_CBR);
            }
            try {
                encoder.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
            } catch (Throwable profileRefused) {
                format.setInteger(MediaFormat.KEY_PROFILE, 0);
                format.setInteger(MediaFormat.KEY_LEVEL, 0);
                encoder.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
            }
            encoder.start();
            frame = new byte[encodeWidth * encodeHeight * 3 / 2];
            final MediaCodec codec = encoder;
            drain = new Thread(() -> drainLoop(codec), "ceesafe-call-video-out");
            drain.start();
            return true;
        } catch (Throwable t) {
            return false;
        }
    }

    /** A camera frame, turned upright into the encoder's layout, encoded. On the camera thread. */
    private static void encode(Image image) {
        MediaCodec codec = encoder;
        if (codec == null) {
            return;
        }
        int w = image.getWidth(), h = image.getHeight();
        Image.Plane[] planes = image.getPlanes();
        ys = plane(planes[0], w, h, ys);
        us = plane(planes[1], w / 2, h / 2, us);
        vs = plane(planes[2], w / 2, h / 2, vs);
        int ow = encodeWidth, oh = encodeHeight;
        if ((sensorRotation == 90 || sensorRotation == 270) ? (ow != h || oh != w) : (ow != w || oh != h)) {
            return;
        }
        rotate(ys, w, h, frame, 0, ow, 1, sensorRotation);
        int chroma = ow * oh;
        if (semiPlanar) {
            rotate(us, w / 2, h / 2, frame, chroma, ow / 2, 2, sensorRotation);
            rotate(vs, w / 2, h / 2, frame, chroma + 1, ow / 2, 2, sensorRotation);
        } else {
            rotate(us, w / 2, h / 2, frame, chroma, ow / 2, 1, sensorRotation);
            rotate(vs, w / 2, h / 2, frame, chroma + chroma / 4, ow / 2, 1, sensorRotation);
        }
        try {
            int index = codec.dequeueInputBuffer(0);
            if (index < 0) {
                return;
            }
            ByteBuffer input = codec.getInputBuffer(index);
            if (input == null || input.capacity() < frame.length) {
                codec.queueInputBuffer(index, 0, 0, image.getTimestamp() / 1000, 0);
                return;
            }
            if (wantKey) {
                wantKey = false;
                Bundle b = new Bundle();
                b.putInt(MediaCodec.PARAMETER_KEY_REQUEST_SYNC_FRAME, 0);
                codec.setParameters(b);
            }
            input.clear();
            input.put(frame);
            codec.queueInputBuffer(index, 0, frame.length, image.getTimestamp() / 1000, 0);
        } catch (Throwable ignored) {
        }
    }

    /** A plane's samples, packed (its rows and pixel stride undone), into `into` (made when it is short). */
    private static byte[] plane(Image.Plane p, int w, int h, byte[] into) {
        if (into == null || into.length != w * h) {
            into = new byte[w * h];
        }
        ByteBuffer b = p.getBuffer();
        int row = p.getRowStride(), pixel = p.getPixelStride();
        if (pixel == 1 && row == w) {
            b.get(into, 0, Math.min(w * h, b.remaining()));
            return into;
        }
        byte[] line = new byte[row];
        for (int y = 0; y < h; y++) {
            int start = y * row;
            int n = Math.min(row, b.capacity() - start);
            if (n <= 0) {
                break;
            }
            b.position(start);
            b.get(line, 0, n);
            int o = y * w;
            for (int x = 0, at = 0; x < w && at < n; x++, at += pixel) {
                into[o + x] = line[at];
            }
        }
        return into;
    }

    /** `src` (w by h) turned `degrees` clockwise into `dst` from `offset`, each sample `step` apart, rows `stride`
     *  samples wide (the turned width, in samples of this plane). */
    private static void rotate(byte[] src, int w, int h, byte[] dst, int offset, int stride, int step, int degrees) {
        int rowStep = stride * step;
        if (degrees == 90) {
            // Turned clockwise: the output is h wide, w high; (x, y) comes from (y, h - 1 - x).
            for (int y = 0; y < w; y++) {
                int o = offset + y * rowStep;
                for (int x = 0; x < h; x++) {
                    dst[o + x * step] = src[(h - 1 - x) * w + y];
                }
            }
        } else if (degrees == 270) {
            // Turned counterclockwise: (x, y) comes from (w - 1 - y, x).
            for (int y = 0; y < w; y++) {
                int o = offset + y * rowStep;
                int sx = w - 1 - y;
                for (int x = 0; x < h; x++) {
                    dst[o + x * step] = src[x * w + sx];
                }
            }
        } else if (degrees == 180) {
            for (int y = 0; y < h; y++) {
                int o = offset + y * rowStep;
                int s = (h - 1 - y) * w + w - 1;
                for (int x = 0; x < w; x++) {
                    dst[o + x * step] = src[s - x];
                }
            }
        } else {
            for (int y = 0; y < h; y++) {
                int o = offset + y * rowStep;
                for (int x = 0; x < w; x++) {
                    dst[o + x * step] = src[y * w + x];
                }
            }
        }
    }

    /** The encoder's output: its parameter sets kept, each frame queued (the parameter sets before a keyframe). */
    private static void drainLoop(MediaCodec codec) {
        MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        while (running || encoder == codec) {
            int index;
            try {
                index = codec.dequeueOutputBuffer(info, 10000);
            } catch (Throwable t) {
                return;
            }
            if (index < 0) {
                if (!running && encoder != codec) {
                    return;
                }
                continue;
            }
            try {
                ByteBuffer out = codec.getOutputBuffer(index);
                if (out != null && info.size > 0) {
                    byte[] data = new byte[info.size];
                    out.position(info.offset);
                    out.get(data, 0, info.size);
                    if ((info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) != 0) {
                        parameterSets = data;
                    } else {
                        boolean key = (info.flags & MediaCodec.BUFFER_FLAG_KEY_FRAME) != 0;
                        byte[] unit = data;
                        if (key && parameterSets != null) {
                            unit = new byte[parameterSets.length + data.length];
                            System.arraycopy(parameterSets, 0, unit, 0, parameterSets.length);
                            System.arraycopy(data, 0, unit, parameterSets.length, data.length);
                        }
                        long timestamp = info.presentationTimeUs * 90 / 1000;
                        synchronized (lock) {
                            if (frames.size() == 8) {
                                frames.removeFirst();
                                frameMeta.removeFirst();
                                wantKey = true;
                            }
                            frames.addLast(unit);
                            frameMeta.addLast(new long[] {timestamp, key ? 1 : 0});
                        }
                    }
                }
                codec.releaseOutputBuffer(index, false);
            } catch (Throwable t) {
                return;
            }
        }
    }

    /** The length of the oldest encoded frame waiting, 0 for none. */
    static int peek() {
        synchronized (lock) {
            byte[] f = frames.peekFirst();
            return f != null ? f.length : 0;
        }
    }

    /** The oldest encoded frame into `into` (as long as `peek` said), its 90 kHz timestamp and keyframe flag into
     *  `meta`: its length, 0 when none waits or it does not fit. */
    static int take(byte[] into, int[] meta) {
        synchronized (lock) {
            byte[] f = frames.peekFirst();
            if (f == null || f.length > into.length) {
                return 0;
            }
            long[] m = frameMeta.peekFirst();
            frames.removeFirst();
            frameMeta.removeFirst();
            System.arraycopy(f, 0, into, 0, f.length);
            meta[0] = (int) m[0];
            meta[1] = (int) m[1];
            return f.length;
        }
    }

    /** 0 a keyframe next; 1 the bitrate; 2 the camera on (1) or off (0); 3 the remote stream `value` ended. */
    static void set(int what, long value) {
        if (what == 0) {
            wantKey = true;
        } else if (what == 1 && value > 0) {
            bitrate = (int) Math.min(value, Integer.MAX_VALUE);
            MediaCodec codec = encoder;
            if (codec != null) {
                try {
                    Bundle b = new Bundle();
                    b.putInt(MediaCodec.PARAMETER_KEY_VIDEO_BITRATE, bitrate);
                    codec.setParameters(b);
                } catch (Throwable ignored) {
                }
            }
        } else if (what == 2) {
            cameraOn = value != 0;
            if (cameraOn) {
                wantKey = true;
            }
        } else if (what == 3 && value >= 0 && value < STREAMS) {
            endStream((int) value);
        }
    }

    // ---- the other side's video ---------------------------------------------------------------------------------

    /** One remote stream (ADR 0317): its SurfaceView and surface, its decoder's thread and queue, the rectangle it is
     *  placed at and the video's size. */
    private static final class Remote {
        final int stream;
        SurfaceView view;
        volatile Surface surface;
        final ArrayDeque<byte[]> queue = new ArrayDeque<>();
        volatile boolean ended;
        /** The decoder (re)started and has had no keyframe yet: it cannot show the frames between. */
        volatile boolean waitingKey = true;
        /** The rectangle as placed (pixels: left, top, width, height), and the video's size (0 until the decoder
         *  says). */
        final int[] box = new int[4];
        volatile int videoWidth, videoHeight, cropLeft, cropTop;

        Remote(int stream) {
            this.stream = stream;
            Thread t = new Thread(this::decodeLoop, "ceesafe-call-video-in-" + stream);
            t.start();
        }

        boolean live() {
            return running && !ended;
        }

        /** The decoder: configured from the first SPS and PPS once the surface exists, again for new ones; each unit
         *  decoded and its picture shown at once. */
        private void decodeLoop() {
            MediaCodec decoder = null;
            Surface configuredOn = null;
            byte[] sps = null, pps = null;
            MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
            while (live()) {
                byte[] unit;
                synchronized (queue) {
                    while (live() && queue.isEmpty()) {
                        try {
                            queue.wait(50);
                        } catch (InterruptedException e) {
                            break;
                        }
                    }
                    unit = queue.pollFirst();
                }
                if (unit == null) {
                    continue;
                }
                byte[][] sets = parameterSetsOf(unit);
                Surface on = surface;
                boolean changed = sets[0] != null && sets[1] != null && (sps == null || !Arrays.equals(sps, sets[0])
                        || !Arrays.equals(pps, sets[1]));
                if (sets[0] != null && sets[1] != null) {
                    sps = sets[0];
                    pps = sets[1];
                }
                if ((decoder == null || changed || configuredOn != on) && sps != null && on != null && on.isValid()) {
                    if (decoder != null) {
                        try {
                            decoder.stop();
                            decoder.release();
                        } catch (Throwable ignored) {
                        }
                        decoder = null;
                    }
                    try {
                        MediaFormat format = MediaFormat.createVideoFormat("video/avc", 720, 1280);
                        format.setByteBuffer("csd-0", ByteBuffer.wrap(withStart(sps)));
                        format.setByteBuffer("csd-1", ByteBuffer.wrap(withStart(pps)));
                        decoder = MediaCodec.createDecoderByType("video/avc");
                        decoder.configure(format, on, null, 0);
                        // Filling the view, cropped (as iOS's aspect fill): another shape is not stretched to it.
                        decoder.setVideoScalingMode(MediaCodec.VIDEO_SCALING_MODE_SCALE_TO_FIT_WITH_CROPPING);
                        decoder.start();
                        configuredOn = on;
                        waitingKey = true;
                    } catch (Throwable t) {
                        decoder = null;
                    }
                }
                if (decoder == null) {
                    waitingKey = true;
                    continue;
                }
                if (waitingKey) {
                    // A delta frame cannot be decoded before its keyframe: dropped until one comes.
                    if (!hasIdr(unit)) {
                        continue;
                    }
                    waitingKey = false;
                }
                try {
                    int index = decoder.dequeueInputBuffer(10000);
                    if (index >= 0) {
                        ByteBuffer input = decoder.getInputBuffer(index);
                        if (input != null && input.capacity() >= unit.length) {
                            input.clear();
                            input.put(unit);
                            decoder.queueInputBuffer(index, 0, unit.length, System.nanoTime() / 1000, 0);
                        } else {
                            decoder.queueInputBuffer(index, 0, 0, 0, 0);
                        }
                    }
                    int out;
                    while ((out = decoder.dequeueOutputBuffer(info, 0)) >= 0
                            || out == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED || out == MediaCodec.INFO_OUTPUT_BUFFERS_CHANGED) {
                        if (out >= 0) {
                            decoder.releaseOutputBuffer(out, true);
                        } else if (out == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                            sized(decoder.getOutputFormat());
                        }
                    }
                } catch (Throwable t) {
                    try {
                        decoder.release();
                    } catch (Throwable ignored) {
                    }
                    decoder = null;
                }
            }
            if (decoder != null) {
                try {
                    decoder.stop();
                    decoder.release();
                } catch (Throwable ignored) {
                }
            }
        }

        /** The decoder's picture size (its crop, where it has one): the view is fitted to it. */
        private void sized(MediaFormat f) {
            int w = f.getInteger(MediaFormat.KEY_WIDTH), h = f.getInteger(MediaFormat.KEY_HEIGHT);
            if (f.containsKey("crop-right") && f.containsKey("crop-left") && f.containsKey("crop-bottom")
                    && f.containsKey("crop-top")) {
                w = f.getInteger("crop-right") - f.getInteger("crop-left") + 1;
                h = f.getInteger("crop-bottom") - f.getInteger("crop-top") + 1;
            }
            int left = f.containsKey("crop-left") ? f.getInteger("crop-left") : 0;
            int top = f.containsKey("crop-top") ? f.getInteger("crop-top") : 0;
            if (w == videoWidth && h == videoHeight && left == cropLeft && top == cropTop) {
                return;
            }
            videoWidth = w;
            videoHeight = h;
            cropLeft = left;
            cropTop = top;
            final Activity a = activity;
            if (a != null) {
                a.runOnUiThread(this::fit);
            }
        }

        /** The view in its rectangle: the whole rectangle when the video's shape is the rectangle's (the decoder
         *  crops to fill it), else the video's shape fitted in it, centred (a landscape camera in a portrait window
         *  is shown whole, with bars). On the activity's thread. */
        void fit() {
            SurfaceView v = view;
            if (v == null || box[2] <= 0 || box[3] <= 0) {
                return;
            }
            // Filling the box (the decoder crops, VIDEO_SCALING_MODE_SCALE_TO_FIT_WITH_CROPPING), but never cutting
            // more than 40% of the picture across: beyond that the view has the video's shape at that scale,
            // centred, and the rest are bars (the owner's choice, as on iOS and macOS).
            int x = box[0], y = box[1], w = box[2], h = box[3];
            int vw = videoWidth, vh = videoHeight;
            if (vw > 0 && vh > 0) {
                double fit = Math.min((double) w / vw, (double) h / vh), fill = Math.max((double) w / vw, (double) h / vh);
                if (fill / fit > MOST_CROP) {
                    double scale = fit * MOST_CROP;
                    int sw = (int) Math.round(vw * scale), sh = (int) Math.round(vh * scale);
                    x += (w - sw) / 2;
                    y += (h - sh) / 2;
                    w = sw;
                    h = sh;
                }
            }
            FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(Math.max(1, w), Math.max(1, h),
                    Gravity.TOP | Gravity.START);
            params.leftMargin = x;
            params.topMargin = y;
            v.setLayoutParams(params);
        }

        /** Its decoder stops, and its view goes (on the activity's thread). */
        void end() {
            ended = true;
            synchronized (queue) {
                queue.clear();
                queue.notifyAll();
            }
            final SurfaceView v = view;
            view = null;
            surface = null;
            final Activity a = activity;
            if (a != null && v != null) {
                a.runOnUiThread(() -> {
                    if (v.getParent() instanceof ViewGroup) {
                        ((ViewGroup) v.getParent()).removeView(v);
                    }
                });
            }
        }
    }

    /** The remote stream `stream`, made at its first use; null when the call video is not running. */
    private static Remote remote(int stream) {
        synchronized (remotes) {
            if (!running || stream < 0 || stream >= STREAMS) {
                return null;
            }
            if (remotes[stream] == null) {
                remotes[stream] = new Remote(stream);
            }
            return remotes[stream];
        }
    }

    /** The remote stream `stream` if it is made, else null. */
    private static Remote existing(int stream) {
        synchronized (remotes) {
            return stream >= 0 && stream < STREAMS ? remotes[stream] : null;
        }
    }

    /** The remote stream `stream` ended (ADR 0317): its decoder and its view go; a later use makes it again. */
    static void endStream(int stream) {
        Remote r;
        synchronized (remotes) {
            r = remotes[stream];
            remotes[stream] = null;
        }
        if (r != null) {
            r.end();
        }
    }

    /** One of the other side's access units (Annex B) for the remote stream `stream`, to decode and show: false when
     *  its queue is full. */
    static boolean show(int stream, byte[] unit) {
        Remote r = remote(stream);
        if (r == null) {
            return false;
        }
        synchronized (r.queue) {
            if (!r.live() || r.queue.size() >= 8) {
                return false;
            }
            r.queue.addLast(unit);
            r.queue.notifyAll();
        }
        // Queued; but while the decoder waits for a keyframe, the program is told so (it asks the other side for one).
        return !r.waitingKey || hasIdr(unit);
    }

    /** Whether an Annex B unit has an IDR slice. */
    private static boolean hasIdr(byte[] s) {
        for (int k = 0; k + 3 < s.length; k++) {
            if (s[k] == 0 && s[k + 1] == 0 && s[k + 2] == 1 && (s[k + 3] & 0x1F) == 5) {
                return true;
            }
        }
        return false;
    }

    /** The SPS and PPS of an Annex B unit, without their start codes; null where it has none. */
    private static byte[][] parameterSetsOf(byte[] s) {
        byte[][] found = new byte[2][];
        int start = -1;
        int k = 0;
        while (k + 3 <= s.length) {
            if (s[k] == 0 && s[k + 1] == 0 && s[k + 2] == 1) {
                if (start >= 0) {
                    keep(found, s, start, k);
                }
                start = k + 3;
                k += 3;
            } else {
                k++;
            }
        }
        if (start >= 0) {
            keep(found, s, start, s.length);
        }
        return found;
    }

    private static void keep(byte[][] found, byte[] s, int start, int end) {
        while (end > start && s[end - 1] == 0) {
            end--;
        }
        if (end <= start) {
            return;
        }
        int kind = s[start] & 0x1F;
        if (kind == 7) {
            found[0] = Arrays.copyOfRange(s, start, end);
        } else if (kind == 8) {
            found[1] = Arrays.copyOfRange(s, start, end);
        }
    }

    private static byte[] withStart(byte[] nal) {
        byte[] out = new byte[nal.length + 4];
        out[3] = 1;
        System.arraycopy(nal, 0, out, 4, nal.length);
        return out;
    }

    // ---- where -------------------------------------------------------------------------------------------------------

    /** Where the remote video (`which` 0), the preview (1) or the remote stream `which` - 1 (2 to 4, ADR 0317) goes,
     *  in the pixels of the frames the program presents
     *  (the runtime converts its points), from the window's top left; `shown` false hides it. The window is made translucent the first
     *  time. */
    static void place(int which, double x, double y, double w, double h, boolean shown) {
        final Activity a = activity;
        if (a == null || !running) {
            return;
        }
        a.runOnUiThread(() -> placeNow(a, which, x, y, w, h, shown));
    }

    private static void placeNow(Activity a, int which, double x, double y, double w, double h, boolean shown) {
        if (!running) {
            return;
        }
        if (!translucent) {
            translucent = true;
            a.getWindow().setFormat(PixelFormat.TRANSLUCENT);
        }
        if (holder == null) {
            // A SurfaceView asks its window for a transparent region, which the system then leaves undrawn: the
            // runtime's window (a NativeActivity's, drawn by the program) would be cut away over the video, the
            // call's controls with it. Its parent here keeps the request; the window's own alpha shows the video.
            holder = new FrameLayout(a) {
                @Override public void requestTransparentRegion(android.view.View child) {}
            };
            a.addContentView(holder, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
        }
        // A stream hidden before its first use is not made (no decoder, no view for it).
        final Remote remote = which == 1 ? null : shown ? remote(which == 0 ? 0 : which - 1) : existing(which == 0 ? 0 : which - 1);
        if (which != 1 && remote == null) {
            return;
        }
        SurfaceView view = remote != null ? remote.view : previewView;
        if (view == null) {
            view = new SurfaceView(a);
            if (remote == null) {
                view.setZOrderMediaOverlay(true); // over the remote video, still under the window
            }
            view.getHolder().addCallback(new SurfaceHolder.Callback() {
                @Override public void surfaceCreated(SurfaceHolder holder) {
                    if (remote != null) {
                        remote.surface = holder.getSurface();
                    } else {
                        previewSurface = holder.getSurface();
                        Handler handler = cameraHandler;
                        if (handler != null) {
                            handler.post(CallVideo::openSession);
                        }
                    }
                }
                @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {}
                @Override public void surfaceDestroyed(SurfaceHolder holder) {
                    if (remote != null) {
                        remote.surface = null;
                    } else {
                        previewSurface = null;
                        Handler handler = cameraHandler;
                        if (handler != null) {
                            handler.post(CallVideo::openSession);
                        }
                    }
                }
            });
            if (remote != null) {
                remote.view = view;
                // The remote videos under the preview: added before it.
                int at = previewView != null && previewView.getParent() == holder ? holder.indexOfChild(previewView) : -1;
                holder.addView(view, at, new FrameLayout.LayoutParams(1, 1, Gravity.TOP | Gravity.START));
            } else {
                previewView = view;
                view.getHolder().setFixedSize(sourceWidth, sourceHeight);
                holder.addView(view, new FrameLayout.LayoutParams(1, 1, Gravity.TOP | Gravity.START));
            }
        }
        if (remote != null) {
            remote.box[0] = (int) Math.round(x);
            remote.box[1] = (int) Math.round(y);
            remote.box[2] = (int) Math.round(w);
            remote.box[3] = (int) Math.round(h);
            remote.fit();
        } else {
            FrameLayout.LayoutParams params = new FrameLayout.LayoutParams((int) Math.max(1, Math.round(w)),
                    (int) Math.max(1, Math.round(h)), Gravity.TOP | Gravity.START);
            params.leftMargin = (int) Math.round(x);
            params.topMargin = (int) Math.round(y);
            view.setLayoutParams(params);
        }
        view.setVisibility(shown ? android.view.View.VISIBLE : android.view.View.INVISIBLE);
    }

    /** Stops the camera, the coders and takes the views away. */
    static void stop() {
        running = false;
        for (int k = 0; k < STREAMS; k++) {
            endStream(k);
        }
        try {
            if (session != null) {
                session.close();
            }
        } catch (Throwable ignored) {
        }
        session = null;
        try {
            if (camera != null) {
                camera.close();
            }
        } catch (Throwable ignored) {
        }
        camera = null;
        MediaCodec codec = encoder;
        encoder = null;
        if (codec != null) {
            try {
                codec.stop();
                codec.release();
            } catch (Throwable ignored) {
            }
        }
        if (reader != null) {
            try {
                reader.close();
            } catch (Throwable ignored) {
            }
            reader = null;
        }
        if (cameraThread != null) {
            cameraThread.quitSafely();
            cameraThread = null;
            cameraHandler = null;
        }
        synchronized (lock) {
            frames.clear();
            frameMeta.clear();
        }
        parameterSets = null;
        final Activity a = activity;
        final SurfaceView preview = previewView;
        final FrameLayout parent = holder;
        final boolean wasTranslucent = translucent;
        previewView = null;
        holder = null;
        previewSurface = null;
        translucent = false;
        if (a != null && (preview != null || parent != null || wasTranslucent)) {
            a.runOnUiThread(() -> {
                for (android.view.View v : new android.view.View[] {preview, parent}) {
                    if (v != null && v.getParent() instanceof ViewGroup) {
                        ((ViewGroup) v.getParent()).removeView(v);
                    }
                }
                if (wasTranslucent) {
                    a.getWindow().setFormat(PixelFormat.RGBX_8888);
                }
            });
        }
        activity = null;
    }
}
