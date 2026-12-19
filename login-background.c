/* Offline GDM build step. Three box passes approximate a Gaussian, with
 * clamped edges. Work at half size, leaving no blur effect in the Shell. */
#include <gdk-pixbuf/gdk-pixbuf.h>

static void blur(GdkPixbuf *src, GdkPixbuf *dest, int vertical, int radius) {
    int width = gdk_pixbuf_get_width(src), height = gdk_pixbuf_get_height(src);
    int pitch = gdk_pixbuf_get_rowstride(src), channels = gdk_pixbuf_get_n_channels(src);
    int step = vertical ? pitch : channels, row = vertical ? channels : pitch;
    int length = vertical ? height : width, count = vertical ? width : height;
    for (int y = 0; y < count; ++y) {
        for (int c = 0; c < 3; ++c) {
            guchar *a = gdk_pixbuf_get_pixels(src) + y * row + c;
            guchar *b = gdk_pixbuf_get_pixels(dest) + y * row + c;
            int sum = 0;
            for (int x = -radius; x <= radius; ++x)
                sum += a[CLAMP(x, 0, length - 1) * step];
            for (int x = 0; x < length; ++x) {
                b[x * step] = (sum + radius) / (2 * radius + 1);
                sum += a[MIN(length - 1, x + radius + 1) * step] - a[MAX(0, x - radius) * step];
            }
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 3) return 1;
    GError *error = NULL;
    GdkPixbuf *a = gdk_pixbuf_new_from_file_at_scale(argv[1], 960, -1, TRUE, &error);
    if (!a) { g_printerr("%s\n", error->message); return 1; }
    GdkPixbuf *b = gdk_pixbuf_copy(a);
    for (int i=0; i<3; ++i) { blur(a, b, 0, 12); blur(b, a, 1, 12); }
    for (int y=0; y<gdk_pixbuf_get_height(a); ++y) {
        guchar *line = gdk_pixbuf_get_pixels(a) + y * gdk_pixbuf_get_rowstride(a);
        for (int x=0; x<gdk_pixbuf_get_width(a); ++x)
            for (int c=0; c<3; ++c)
                line[x*gdk_pixbuf_get_n_channels(a)+c] *= 0.69;
    }
    GdkPixbuf *out = gdk_pixbuf_scale_simple(a, 1920, 2*gdk_pixbuf_get_height(a), GDK_INTERP_BILINEAR);
    if (!gdk_pixbuf_save(out, argv[2], "png", &error, NULL)) {
        g_printerr("%s\n", error->message);
        return 1;
    }
    g_object_unref(out);
    g_object_unref(b);
    g_object_unref(a);
    return 0;
}
