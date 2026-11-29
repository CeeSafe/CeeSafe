// SPDX-License-Identifier: MIT
// Call video (ADR 0279): the front camera encoded as H.264 by MediaCodec, and the other side's H.264 decoded by
// MediaCodec onto a SurfaceView under the activity's window, with the camera's preview on another. Camera2's frames
// come through an ImageReader (YUV 4:2:0), are turned upright (portrait, as the MAUI app sends) and fed to the encoder;
// its output, Annex B with the codec's SPS and PPS before each keyframe, waits for the program in a queue of eight.
// The SurfaceViews sit behind the window (the preview over the remote video): the window is made translucent, and the
// program leaves their rectangles transparent. CAMERA is asked first by Picker (dialog kind 15). One call at a time.
package org.ceesafe.window;

import android.app.Activity;
import android.content.Context;
import android.graphics.ImageFormat;
import android.graphics.PixelFormat;
import android.graphics.Rect;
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
import android.view.AttachedSurfaceControl;
import android.view.SurfaceControl;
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
    private static SurfaceView remoteView, previewView;
    private static volatile Surface remoteSurface, previewSurface;
    private static Thread decodeThread;
    private static final ArrayDeque<byte[]> decodeQueue = new ArrayDeque<>();
    private static boolean translucent;
    /** The decoder (re)started and has had no keyframe yet: it cannot show the frames between. */
    private static volatile boolean waitingKey = true;
    /** The views' parent: it keeps the system from cutting the window away over them (see `place`). */
    private static FrameLayout holder;
    /** The remote rectangle as placed (pixels: left, top, width, height), and the video's size (0 until the decoder
     *  tells it). */
    private static final int[] remoteBox = new int[4];
    private static volatile int videoWidth, videoHeight, cropLeft, cropTop;
    /** API level 33 onward: the video and the preview are child surfaces of the window's own (SurfaceControl), placed
     *  by transactions; a NativeActivity's window has no hardware rendering, which a SurfaceView needs to follow its
     *  view's moves. */
    private static SurfaceControl remoteControl, previewControl;
    private static final int[] previewBox = new int[4];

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
            // The camera's frames: the size nearest the asked one (its long side the asked long side).
            int longSide = Math.max(width, height), shortSide = Math.min(width, height);
            Size best = null;
            if (map != null) {
                for (Size s : map.getOutputSizes(ImageFormat.YUV_420_888)) {
                    if (best == null || Math.abs(s.getWidth() - longSide) + Math.abs(s.getHeight() - shortSide)
                            < Math.abs(best.getWidth() - longSide) + Math.abs(best.getHeight() - shortSide)) {
                        best = s;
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
            startDecoder();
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
            format.setInteger(MediaFormat.KEY_LEVEL, MediaCodecInfo.CodecProfileLevel.AVCLevel31);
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

    /** 0 a keyframe next; 1 the bitrate; 2 the camera on (1) or off (0). */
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
        }
    }

    // ---- the other side's video -----------------------------------------------------------------------------------

    private static void startDecoder() {
        decodeThread = new Thread(CallVideo::decodeLoop, "ceesafe-call-video-in");
        decodeThread.start();
    }

    /** One of the other side's access units (Annex B), to decode and show: false when the queue is full. */
    static boolean show(byte[] unit) {
        synchronized (decodeQueue) {
            if (!running || decodeQueue.size() >= 8) {
                return false;
            }
            decodeQueue.addLast(unit);
            decodeQueue.notifyAll();
        }
        // Queued; but while the decoder waits for a keyframe, the program is told so (it asks the other side for one).
        return !waitingKey || hasIdr(unit);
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

    /** The decoder: configured from the first SPS and PPS once the remote surface exists, again for new ones; each
     *  unit decoded and its picture shown at once. */
    private static void decodeLoop() {
        MediaCodec decoder = null;
        Surface configuredOn = null;
        byte[] sps = null, pps = null;
        MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        while (running) {
            byte[] unit;
            synchronized (decodeQueue) {
                while (running && decodeQueue.isEmpty()) {
                    try {
                        decodeQueue.wait(50);
                    } catch (InterruptedException e) {
                        break;
                    }
                }
                unit = decodeQueue.pollFirst();
            }
            if (unit == null) {
                continue;
            }
            byte[][] sets = parameterSetsOf(unit);
            Surface surface = remoteSurface;
            boolean changed = sets[0] != null && sets[1] != null && (sps == null || !Arrays.equals(sps, sets[0])
                    || !Arrays.equals(pps, sets[1]));
            if (sets[0] != null && sets[1] != null) {
                sps = sets[0];
                pps = sets[1];
            }
            if ((decoder == null || changed || configuredOn != surface) && sps != null && surface != null
                    && surface.isValid()) {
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
                    decoder.configure(format, surface, null, 0);
                    // Filling the view, cropped (as iOS's aspect fill): another shape is not stretched to it.
                    decoder.setVideoScalingMode(MediaCodec.VIDEO_SCALING_MODE_SCALE_TO_FIT_WITH_CROPPING);
                    decoder.start();
                    configuredOn = surface;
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
                while ((out = decoder.dequeueOutputBuffer(info, 0)) >= 0 || out == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED
                        || out == MediaCodec.INFO_OUTPUT_BUFFERS_CHANGED) {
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

    /** The decoder's picture size (its crop, where it has one): the remote view is fitted to it. */
    private static void sized(MediaFormat f) {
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
            a.runOnUiThread(CallVideo::fitRemote);
        }
    }

    /** The remote view in its rectangle: the whole rectangle when the video's shape is the rectangle's (the decoder
     *  crops to fill it), else the video's shape fitted in it, centred (a landscape camera in a portrait window is
     *  shown whole, with bars). On the activity's thread. */
    private static void fitRemote() {
        if (remoteControl != null) {
            geometry(remoteControl, remoteBox, videoWidth, videoHeight, cropLeft, cropTop, false);
            return;
        }
        SurfaceView view = remoteView;
        if (view == null || remoteBox[2] <= 0 || remoteBox[3] <= 0) {
            return;
        }
        int x = remoteBox[0], y = remoteBox[1], w = remoteBox[2], h = remoteBox[3];
        int vw = videoWidth, vh = videoHeight;
        if (vw > 0 && vh > 0 && (vw > vh) != (w > h)) {
            if ((long) vw * h > (long) vh * w) {
                int fitted = (int) ((long) w * vh / vw);
                y += (h - fitted) / 2;
                h = fitted;
            } else {
                int fitted = (int) ((long) h * vw / vh);
                x += (w - fitted) / 2;
                w = fitted;
            }
        }
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(Math.max(1, w), Math.max(1, h),
                Gravity.TOP | Gravity.START);
        params.leftMargin = x;
        params.topMargin = y;
        view.setLayoutParams(params);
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

    /** Where the remote video (`which` 0) or the preview (1) goes, in the pixels of the frames the program presents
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
        if (android.os.Build.VERSION.SDK_INT >= 33 && placeControl(a, which, x, y, w, h, shown)) {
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
        SurfaceView view = which == 0 ? remoteView : previewView;
        if (view == null) {
            view = new SurfaceView(a);
            final boolean remote = which == 0;
            if (!remote) {
                view.setZOrderMediaOverlay(true); // over the remote video, still under the window
            }
            view.getHolder().addCallback(new SurfaceHolder.Callback() {
                @Override public void surfaceCreated(SurfaceHolder holder) {
                    if (remote) {
                        remoteSurface = holder.getSurface();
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
                    if (remote) {
                        remoteSurface = null;
                    } else {
                        previewSurface = null;
                        Handler handler = cameraHandler;
                        if (handler != null) {
                            handler.post(CallVideo::openSession);
                        }
                    }
                }
            });
            if (which == 0) {
                remoteView = view;
            } else {
                previewView = view;
                view.getHolder().setFixedSize(sourceWidth, sourceHeight);
            }
            holder.addView(view, new FrameLayout.LayoutParams(1, 1, Gravity.TOP | Gravity.START));
        }
        if (which == 0) {
            remoteBox[0] = (int) Math.round(x);
            remoteBox[1] = (int) Math.round(y);
            remoteBox[2] = (int) Math.round(w);
            remoteBox[3] = (int) Math.round(h);
            fitRemote();
        } else {
            FrameLayout.LayoutParams params = new FrameLayout.LayoutParams((int) Math.max(1, Math.round(w)),
                    (int) Math.max(1, Math.round(h)), Gravity.TOP | Gravity.START);
            params.leftMargin = (int) Math.round(x);
            params.topMargin = (int) Math.round(y);
            view.setLayoutParams(params);
        }
        view.setVisibility(shown ? android.view.View.VISIBLE : android.view.View.INVISIBLE);
    }

    /** API 33 onward: the child surface `which` of the window's (made the first time, under the window's own layer),
     *  placed. False when the window has none (the views are used then). */
    private static boolean placeControl(Activity a, int which, double x, double y, double w, double h, boolean shown) {
        AttachedSurfaceControl root = a.getWindow().getRootSurfaceControl();
        if (root == null) {
            return false;
        }
        if (!translucent) {
            translucent = true;
            a.getWindow().setFormat(PixelFormat.TRANSLUCENT);
        }
        SurfaceControl control = which == 0 ? remoteControl : previewControl;
        if (control == null) {
            SurfaceControl.Builder b = new SurfaceControl.Builder().setName(which == 0 ? "ceesafe-call-video"
                    : "ceesafe-call-preview").setFormat(PixelFormat.RGBA_8888).setHidden(false);
            if (which == 1) {
                b.setBufferSize(sourceWidth, sourceHeight);
            }
            control = b.build();
            SurfaceControl.Transaction t = root.buildReparentTransaction(control);
            if (t == null) {
                control.release();
                return false;
            }
            // Under the window's own pixels (its layer is 0), the preview over the video.
            t.setLayer(control, which == 0 ? -2 : -1);
            t.apply();
            Surface surface = new Surface(control);
            if (which == 0) {
                remoteControl = control;
                remoteSurface = surface;
            } else {
                previewControl = control;
                previewSurface = surface;
                Handler handler = cameraHandler;
                if (handler != null) {
                    handler.post(CallVideo::openSession);
                }
            }
        }
        int[] box = which == 0 ? remoteBox : previewBox;
        box[0] = (int) Math.round(x);
        box[1] = (int) Math.round(y);
        box[2] = (int) Math.round(w);
        box[3] = (int) Math.round(h);
        SurfaceControl.Transaction t = new SurfaceControl.Transaction();
        t.setVisibility(control, shown && box[2] > 0 && box[3] > 0);
        t.apply();
        if (which == 0) {
            fitRemote();
        } else {
            // The camera's frames are landscape, turned upright on the screen: their middle, cut to the box's shape.
            geometry(control, box, sourceWidth, sourceHeight, 0, 0, sensorRotation == 90 || sensorRotation == 270);
        }
        return true;
    }

    /** A child surface's buffer (`bw` by `bh` from `left`, `top`; `turned` when the screen shows it turned a quarter)
     *  shown in `box`: filling it, its middle cut to the box's shape. */
    @SuppressWarnings("deprecation")
    private static void geometry(SurfaceControl control, int[] box, int bw, int bh, int left, int top, boolean turned) {
        if (box[2] <= 0 || box[3] <= 0) {
            return;
        }
        Rect source = null;
        Rect dest = new Rect(box[0], box[1], box[0] + box[2], box[1] + box[3]);
        if (bw > 0 && bh > 0) {
            int sw = turned ? bh : bw, sh = turned ? bw : bh; // as the screen shows it
            boolean fill = true; // as iOS's aspect fill: the box filled, the picture's middle (the owner's choice)
            if (fill) {
                // The part of the picture with the box's shape, in the picture's own (unturned) coordinates.
                long cw = sw, ch = sh;
                if ((long) sw * box[3] > (long) sh * box[2]) {
                    cw = (long) sh * box[2] / box[3];
                } else {
                    ch = (long) sw * box[3] / box[2];
                }
                int ox = (int) ((sw - cw) / 2), oy = (int) ((sh - ch) / 2);
                source = turned ? new Rect(left + oy, top + ox, left + oy + (int) ch, top + ox + (int) cw)
                        : new Rect(left + ox, top + oy, left + ox + (int) cw, top + oy + (int) ch);
            } else {
                long fw = box[2], fh = box[3];
                if ((long) sw * box[3] > (long) sh * box[2]) {
                    fh = (long) box[2] * sh / sw;
                } else {
                    fw = (long) box[3] * sw / sh;
                }
                int dx = box[0] + (int) ((box[2] - fw) / 2), dy = box[1] + (int) ((box[3] - fh) / 2);
                dest = new Rect(dx, dy, dx + (int) fw, dy + (int) fh);
                source = new Rect(left, top, left + bw, top + bh);
            }
        }
        SurfaceControl.Transaction t = new SurfaceControl.Transaction();
        t.setGeometry(control, source, dest, Surface.ROTATION_0);
        t.apply();
    }

    /** Stops the camera, the coders and takes the views away. */
    static void stop() {
        running = false;
        synchronized (decodeQueue) {
            decodeQueue.clear();
            decodeQueue.notifyAll();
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
        if (android.os.Build.VERSION.SDK_INT >= 33) {
            SurfaceControl.Transaction t = new SurfaceControl.Transaction();
            boolean any = false;
            for (SurfaceControl c : new SurfaceControl[] {remoteControl, previewControl}) {
                if (c != null) {
                    t.reparent(c, null);
                    any = true;
                }
            }
            if (any) {
                t.apply();
            }
            for (SurfaceControl c : new SurfaceControl[] {remoteControl, previewControl}) {
                if (c != null) {
                    c.release();
                }
            }
            remoteControl = null;
            previewControl = null;
        }
        final Activity a = activity;
        final SurfaceView remote = remoteView, preview = previewView;
        final FrameLayout parent = holder;
        final boolean wasTranslucent = translucent;
        remoteView = null;
        previewView = null;
        holder = null;
        videoWidth = 0;
        videoHeight = 0;
        waitingKey = true;
        remoteSurface = null;
        previewSurface = null;
        translucent = false;
        if (a != null && (remote != null || preview != null || parent != null || wasTranslucent)) {
            a.runOnUiThread(() -> {
                for (android.view.View v : new android.view.View[] {remote, preview, parent}) {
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
