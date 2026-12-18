package org.ceesafe.window;

import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.pdf.PdfRenderer;
import android.os.ParcelFileDescriptor;
import java.io.File;
import java.nio.ByteBuffer;

/**
 * lib/std's PdfDocument on Android (ADR 0418): a PDF's pages drawn by PdfRenderer. The runtime calls these from any
 * thread; PdfRenderer opens one page at a time, so each document is used under its own lock.
 */
public final class PdfPages {
    private PdfPages() {}

    /** The document at {@code path}, or null when Android does not read it as a PDF. */
    public static Object open(String path) {
        ParcelFileDescriptor file = null;
        try {
            file = ParcelFileDescriptor.open(new File(path), ParcelFileDescriptor.MODE_READ_ONLY);
            return new PdfRenderer(file);
        } catch (Throwable e) {
            if (file != null) {
                try {
                    file.close();
                } catch (Throwable ignored) {
                }
            }
            return null;
        }
    }

    public static int count(Object document) {
        PdfRenderer renderer = (PdfRenderer) document;
        synchronized (renderer) {
            return renderer.getPageCount();
        }
    }

    /** The page's width and height in points (PdfRenderer's own unit), the width in the high 32 bits; -1 on failure. */
    public static long size(Object document, int index) {
        PdfRenderer renderer = (PdfRenderer) document;
        synchronized (renderer) {
            try (PdfRenderer.Page page = renderer.openPage(index)) {
                return ((long) page.getWidth() << 32) | (page.getHeight() & 0xFFFFFFFFL);
            } catch (Throwable e) {
                return -1;
            }
        }
    }

    /** The page scaled to {@code width} x {@code height} on white, its pixels copied into {@code out} as RGBA bytes. */
    public static boolean render(Object document, int index, int width, int height, ByteBuffer out) {
        PdfRenderer renderer = (PdfRenderer) document;
        Bitmap bitmap = null;
        synchronized (renderer) {
            try (PdfRenderer.Page page = renderer.openPage(index)) {
                bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
                bitmap.eraseColor(Color.WHITE);
                page.render(bitmap, null, null, PdfRenderer.Page.RENDER_MODE_FOR_DISPLAY);
                out.rewind();
                bitmap.copyPixelsToBuffer(out); // ARGB_8888 is laid out R, G, B, A in memory
                return true;
            } catch (Throwable e) {
                return false;
            } finally {
                if (bitmap != null) {
                    bitmap.recycle();
                }
            }
        }
    }

    public static void close(Object document) {
        PdfRenderer renderer = (PdfRenderer) document;
        synchronized (renderer) {
            try {
                renderer.close();
            } catch (Throwable ignored) {
            }
        }
    }
}
