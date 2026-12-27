#include "export-client.h"
#include "masa.h"
#include <QElapsedTimer>
#include <cerrno>
#include <cstring>
#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

using Manager = hyprland_toplevel_export_manager_v1;
using Frame = hyprland_toplevel_export_frame_v1;

// Each capture has its own Wayland connection in a bounded worker pool. The
// compositor never waits on the UI thread, and no window image reaches disk.
struct Capture {
    wl_display *display = nullptr;
    wl_registry *registry = nullptr;
    Manager *manager = nullptr;
    wl_shm *shm = nullptr;
    Frame *frame = nullptr;
    wl_buffer *buffer = nullptr;
    void *pixels = MAP_FAILED;
    uint32_t w = 0, h = 0, stride = 0, format = 0;
    size_t size = 0;
    bool done = false, ready = false, flip = false;
    ~Capture() {
        if (frame)
            hyprland_toplevel_export_frame_v1_destroy(frame);
        if (buffer)
            wl_buffer_destroy(buffer);
        if (manager)
            hyprland_toplevel_export_manager_v1_destroy(manager);
        if (shm)
            wl_shm_destroy(shm);
        if (registry)
            wl_registry_destroy(registry);
        if (display) {
            wl_display_flush(display);
            wl_display_disconnect(display);
        }
        if (pixels != MAP_FAILED)
            munmap(pixels, size);
    }
    QImage::Format pixelType() const {
        switch (format) {
        case WL_SHM_FORMAT_ARGB8888:
            return QImage::Format_ARGB32_Premultiplied;
        case WL_SHM_FORMAT_XRGB8888:
            return QImage::Format_RGB32;
        case WL_SHM_FORMAT_ABGR8888:
            return QImage::Format_RGBA8888_Premultiplied;
        case WL_SHM_FORMAT_XBGR8888:
            return QImage::Format_RGBX8888;
        case WL_SHM_FORMAT_XBGR2101010:
            return QImage::Format_BGR30;
        case WL_SHM_FORMAT_XRGB2101010:
            return QImage::Format_RGB30;
        case WL_SHM_FORMAT_ARGB2101010:
            return QImage::Format_A2RGB30_Premultiplied;
        case WL_SHM_FORMAT_ABGR2101010:
            return QImage::Format_A2BGR30_Premultiplied;
        default:
            return QImage::Format_Invalid;
        }
    }
    void copy() {
        if (!shm || !w || !h || w > 16384 || h > 16384 || stride < w * 4 || uint64_t(stride) * h > 96 * 1024 * 1024 ||
            pixelType() == QImage::Format_Invalid) {
            done = true;
            return;
        }
        size = size_t(stride) * h;
        int fd = memfd_create("masa-preview", MFD_CLOEXEC);
        if (fd < 0) {
            done = true;
            return;
        }
        if (ftruncate(fd, static_cast<off_t>(size)) == 0)
            pixels = mmap(nullptr, size, PROT_READ, MAP_SHARED, fd, 0);
        if (pixels != MAP_FAILED) {
            auto pool = wl_shm_create_pool(shm, fd, static_cast<int>(size));
            if (pool) {
                buffer = wl_shm_pool_create_buffer(pool, 0, w, h, stride, format);
                wl_shm_pool_destroy(pool);
            }
        }
        close(fd);
        if (!buffer) {
            done = true;
            return;
        }
        hyprland_toplevel_export_frame_v1_copy(frame, buffer, 1);
    }
};
static const wl_registry_listener globals = {[](void *p, wl_registry *r, uint32_t name, const char *iface, uint32_t version) {
                                                 auto c = static_cast<Capture *>(p);
                                                 if (!strcmp(iface, "wl_shm"))
                                                     c->shm = static_cast<wl_shm *>(wl_registry_bind(r, name, &wl_shm_interface, 1));
                                                 if (!strcmp(iface, "hyprland_toplevel_export_manager_v1"))
                                                     c->manager = static_cast<Manager *>(wl_registry_bind(
                                                         r, name, &hyprland_toplevel_export_manager_v1_interface, qMin(2u, version)));
                                             },
                                             [](void *, wl_registry *, uint32_t) {}};
static const hyprland_toplevel_export_frame_v1_listener frameListener = {
    [](void *p, Frame *, uint32_t fmt, uint32_t w, uint32_t h, uint32_t stride) {
        auto c = static_cast<Capture *>(p);
        c->w = w;
        c->h = h;
        c->format = fmt;
        c->stride = stride;
    },
    [](void *, Frame *, uint32_t, uint32_t, uint32_t, uint32_t) {},
    [](void *p, Frame *, uint32_t flags) { static_cast<Capture *>(p)->flip = flags & 1; },
    [](void *p, Frame *, uint32_t, uint32_t, uint32_t) {
        auto c = static_cast<Capture *>(p);
        c->done = c->ready = true;
    },
    [](void *p, Frame *) { static_cast<Capture *>(p)->done = true; },
    [](void *, Frame *, uint32_t, uint32_t, uint32_t) {},
    [](void *p, Frame *) { static_cast<Capture *>(p)->copy(); }};
QImage preview(quint32 address) {
    Capture c;
    c.display = wl_display_connect(nullptr);
    if (!c.display)
        return {};
    c.registry = wl_display_get_registry(c.display);
    if (!c.registry)
        return {};
    wl_registry_add_listener(c.registry, &globals, &c);
    QElapsedTimer t;
    t.start();
    while (!c.done && t.elapsed() < 1300) {
        if (wl_display_dispatch_pending(c.display) < 0)
            break;
        if (!c.frame && c.shm && c.manager) {
            c.frame = hyprland_toplevel_export_manager_v1_capture_toplevel(c.manager, 0, address);
            if (!c.frame)
                break;
            hyprland_toplevel_export_frame_v1_add_listener(c.frame, &frameListener, &c);
        }
        if (c.done)
            break;
        if (wl_display_flush(c.display) < 0 && errno != EAGAIN)
            break;
        pollfd fd{wl_display_get_fd(c.display), POLLIN, 0};
        int result = poll(&fd, 1, 125);
        if (result < 0 && errno != EINTR)
            break;
        if (result > 0 && (!(fd.revents & POLLIN) || wl_display_dispatch(c.display) < 0))
            break;
    }
    if (!c.ready || c.pixels == MAP_FAILED)
        return {};
    QImage img(static_cast<const uchar *>(c.pixels), int(c.w), int(c.h), c.stride, c.pixelType());
    auto thumb = img.scaled(590, 350, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (thumb.constBits() == img.constBits())
        thumb = img.copy();
    return c.flip ? thumb.flipped(Qt::Vertical) : thumb;
}
