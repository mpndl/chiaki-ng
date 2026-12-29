// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include "waylandmousecapture.h"

#include <QGuiApplication>

#ifdef CHIAKI_HAVE_WAYLAND_POINTER_LOCK

#include <QLoggingCategory>
#include <QTimer>
#include <QWaylandClientExtension>
#include <QWindow>
#include <QtGui/qguiapplication_platform.h>
#include <qpa/qplatformnativeinterface.h>

#include <memory>

#include <wayland-client.h>

extern "C" {
#include "pointer-constraints-unstable-v1-client-protocol.h"
#include "relative-pointer-unstable-v1-client-protocol.h"
}

Q_LOGGING_CATEGORY(lcWaylandMouseCapture, "chiaki.gui.waylandcapture", QtInfoMsg)

namespace {

class PointerConstraintsExtension final
    : public QWaylandClientExtensionTemplate<PointerConstraintsExtension>
{
public:
    PointerConstraintsExtension()
        : QWaylandClientExtensionTemplate(1)
    {
    }

    ~PointerConstraintsExtension() override
    {
        destroyObject();
    }

    static const wl_interface *interface()
    {
        return &zwp_pointer_constraints_v1_interface;
    }

    void init(wl_registry *registry, int id, int version)
    {
        m_object = static_cast<zwp_pointer_constraints_v1 *>(
            wl_registry_bind(registry, id, &zwp_pointer_constraints_v1_interface, version));
    }

    void ensureInitialized()
    {
        if (!isActive() && !m_object)
            initialize();
    }

    zwp_pointer_constraints_v1 *object() const { return m_object; }

    void destroyObject()
    {
        if (m_object) {
            zwp_pointer_constraints_v1_destroy(m_object);
            m_object = nullptr;
        }
    }

private:
    zwp_pointer_constraints_v1 *m_object = nullptr;
};

class RelativePointerManagerExtension final
    : public QWaylandClientExtensionTemplate<RelativePointerManagerExtension>
{
public:
    RelativePointerManagerExtension()
        : QWaylandClientExtensionTemplate(1)
    {
    }

    ~RelativePointerManagerExtension() override
    {
        destroyObject();
    }

    static const wl_interface *interface()
    {
        return &zwp_relative_pointer_manager_v1_interface;
    }

    void init(wl_registry *registry, int id, int version)
    {
        m_object = static_cast<zwp_relative_pointer_manager_v1 *>(
            wl_registry_bind(registry, id, &zwp_relative_pointer_manager_v1_interface, version));
    }

    void ensureInitialized()
    {
        if (!isActive() && !m_object)
            initialize();
    }

    zwp_relative_pointer_manager_v1 *object() const { return m_object; }

    void destroyObject()
    {
        if (m_object) {
            zwp_relative_pointer_manager_v1_destroy(m_object);
            m_object = nullptr;
        }
    }

private:
    zwp_relative_pointer_manager_v1 *m_object = nullptr;
};

} // namespace

class WaylandMouseCapture::Private
{
public:
    explicit Private(WaylandMouseCapture *q)
        : q(q)
    {
        if (!WaylandMouseCapture::platformIsWayland())
            return;

        pointer_constraints = std::make_unique<PointerConstraintsExtension>();
        relative_pointer_manager = std::make_unique<RelativePointerManagerExtension>();

        QObject::connect(pointer_constraints.get(), &QWaylandClientExtension::activeChanged,
                         q, [this]() { handleExtensionActiveChanged(); });
        QObject::connect(relative_pointer_manager.get(), &QWaylandClientExtension::activeChanged,
                         q, [this]() { handleExtensionActiveChanged(); });
    }

    ~Private()
    {
        stop();
        pointer_constraints.reset();
        relative_pointer_manager.reset();
        flush();
    }

    bool isSupported()
    {
        if (!pointer_constraints || !relative_pointer_manager)
            return false;
        pointer_constraints->ensureInitialized();
        relative_pointer_manager->ensureInitialized();
        return pointer_constraints->isActive() &&
               relative_pointer_manager->isActive() &&
               pointer_constraints->object() &&
               relative_pointer_manager->object();
    }

    bool start(QWindow *window)
    {
        if (captured)
            return true;
        if (!isSupported() || !window)
            return false;

        auto *native_app = qGuiApp
            ? qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()
            : nullptr;
        if (!native_app)
            return false;

        display = native_app->display();
        wl_pointer *pointer = native_app->pointer();
        wl_surface *surface = static_cast<wl_surface *>(
            QGuiApplication::platformNativeInterface()->nativeResourceForWindow("surface", window));
        if (!display || !pointer || !surface) {
            qCWarning(lcWaylandMouseCapture)
                << "Cannot start native Wayland capture: missing display/pointer/surface";
            return false;
        }

        relative_pointer = zwp_relative_pointer_manager_v1_get_relative_pointer(
            relative_pointer_manager->object(), pointer);
        if (!relative_pointer)
            return false;

        static const zwp_relative_pointer_v1_listener relative_listener = {
            &Private::handleRelativeMotion
        };
        if (zwp_relative_pointer_v1_add_listener(relative_pointer, &relative_listener, this) != 0) {
            destroyRelativePointer();
            return false;
        }

        locked_pointer = zwp_pointer_constraints_v1_lock_pointer(
            pointer_constraints->object(), surface, pointer, nullptr,
            ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);
        if (!locked_pointer) {
            destroyRelativePointer();
            return false;
        }

        static const zwp_locked_pointer_v1_listener locked_listener = {
            &Private::handleLocked,
            &Private::handleUnlocked
        };
        if (zwp_locked_pointer_v1_add_listener(locked_pointer, &locked_listener, this) != 0) {
            destroyLockedPointer();
            destroyRelativePointer();
            return false;
        }

        captured = true;
        locked = false;
        flush();
        qCInfo(lcWaylandMouseCapture) << "Requested Wayland pointer lock + relative pointer";
        return true;
    }

    void stop()
    {
        if (!captured && !locked_pointer && !relative_pointer)
            return;

        destroyLockedPointer();
        destroyRelativePointer();
        captured = false;
        locked = false;
        flush();
        qCInfo(lcWaylandMouseCapture) << "Released Wayland pointer lock + relative pointer";
    }

    bool isCaptured() const
    {
        return captured && relative_pointer;
    }

    QString backendName() const
    {
        if (captured)
            return QStringLiteral("Wayland (pointer lock)");
        return isSupportedConst()
            ? QStringLiteral("Wayland (pointer lock ready)")
            : QStringLiteral("Wayland (cursor fallback)");
    }

private:
    bool isSupportedConst() const
    {
        return pointer_constraints && relative_pointer_manager &&
               pointer_constraints->isActive() && relative_pointer_manager->isActive() &&
               pointer_constraints->object() && relative_pointer_manager->object();
    }

    void handleExtensionActiveChanged()
    {
        if (!pointer_constraints || !relative_pointer_manager)
            return;

        if (!pointer_constraints->isActive())
            pointer_constraints->destroyObject();
        if (!relative_pointer_manager->isActive())
            relative_pointer_manager->destroyObject();

        if (captured && (!pointer_constraints->isActive() ||
                         !relative_pointer_manager->isActive())) {
            scheduleCaptureLost(QStringLiteral("Wayland pointer capture protocol disappeared"));
        }
    }

    void scheduleCaptureLost(const QString &reason)
    {
        QTimer::singleShot(0, q, [this, reason]() {
            if (!captured)
                return;
            stop();
            Q_EMIT q->captureLost(reason);
        });
    }

    void destroyLockedPointer()
    {
        if (locked_pointer) {
            zwp_locked_pointer_v1_destroy(locked_pointer);
            locked_pointer = nullptr;
        }
        locked = false;
    }

    void destroyRelativePointer()
    {
        if (relative_pointer) {
            zwp_relative_pointer_v1_destroy(relative_pointer);
            relative_pointer = nullptr;
        }
    }

    void flush()
    {
        if (display)
            wl_display_flush(display);
    }

    static void handleRelativeMotion(void *data,
                                     zwp_relative_pointer_v1 *,
                                     uint32_t,
                                     uint32_t,
                                     wl_fixed_t dx,
                                     wl_fixed_t dy,
                                     wl_fixed_t dx_unaccel,
                                     wl_fixed_t dy_unaccel)
    {
        auto *self = static_cast<Private *>(data);
        if (!self->captured)
            return;

        // Prefer unaccelerated deltas so the aim filter gets raw mouse counts.
        // Fall back to the compositor-accelerated delta if a compositor reports
        // an empty unaccelerated pair for a non-zero motion event.
        double x = wl_fixed_to_double(dx_unaccel);
        double y = wl_fixed_to_double(dy_unaccel);
        if (x == 0.0 && y == 0.0) {
            x = wl_fixed_to_double(dx);
            y = wl_fixed_to_double(dy);
        }
        if (x != 0.0 || y != 0.0)
            Q_EMIT self->q->relativeMotion(x, y);
    }

    static void handleLocked(void *data, zwp_locked_pointer_v1 *)
    {
        auto *self = static_cast<Private *>(data);
        self->locked = true;
        qCInfo(lcWaylandMouseCapture) << "Wayland pointer lock activated";
        Q_EMIT self->q->pointerLocked();
    }

    static void handleUnlocked(void *data, zwp_locked_pointer_v1 *)
    {
        auto *self = static_cast<Private *>(data);
        self->locked = false;
        if (!self->captured)
            return;
        qCInfo(lcWaylandMouseCapture) << "Wayland pointer lock deactivated by compositor";
        self->scheduleCaptureLost(QStringLiteral("Wayland pointer lock was released by the compositor"));
    }

    WaylandMouseCapture *q = nullptr;
    std::unique_ptr<PointerConstraintsExtension> pointer_constraints;
    std::unique_ptr<RelativePointerManagerExtension> relative_pointer_manager;
    wl_display *display = nullptr;
    zwp_relative_pointer_v1 *relative_pointer = nullptr;
    zwp_locked_pointer_v1 *locked_pointer = nullptr;
    bool captured = false;
    bool locked = false;
};

#else // CHIAKI_HAVE_WAYLAND_POINTER_LOCK

class WaylandMouseCapture::Private
{
};

#endif // CHIAKI_HAVE_WAYLAND_POINTER_LOCK

bool WaylandMouseCapture::platformIsWayland()
{
    return QGuiApplication::platformName().startsWith(QStringLiteral("wayland"), Qt::CaseInsensitive);
}

#ifdef CHIAKI_HAVE_WAYLAND_POINTER_LOCK

WaylandMouseCapture::WaylandMouseCapture(QObject *parent)
    : QObject(parent)
    , d(new Private(this))
{
}

WaylandMouseCapture::~WaylandMouseCapture()
{
    delete d;
    d = nullptr;
}

bool WaylandMouseCapture::isSupported()
{
    return d && d->isSupported();
}

bool WaylandMouseCapture::start(QWindow *window)
{
    return d && d->start(window);
}

void WaylandMouseCapture::stop()
{
    if (d)
        d->stop();
}

bool WaylandMouseCapture::isCaptured() const
{
    return d && d->isCaptured();
}

QString WaylandMouseCapture::backendName() const
{
    return d ? d->backendName() : QStringLiteral("Wayland");
}

#else

WaylandMouseCapture::WaylandMouseCapture(QObject *parent)
    : QObject(parent)
{
}

WaylandMouseCapture::~WaylandMouseCapture() = default;

bool WaylandMouseCapture::isSupported()
{
    return false;
}

bool WaylandMouseCapture::start(QWindow *)
{
    return false;
}

void WaylandMouseCapture::stop()
{
}

bool WaylandMouseCapture::isCaptured() const
{
    return false;
}

QString WaylandMouseCapture::backendName() const
{
    return QStringLiteral("Wayland (native pointer lock unavailable)");
}

#endif
