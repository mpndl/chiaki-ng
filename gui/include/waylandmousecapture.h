// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#pragma once

#include <QObject>
#include <QString>

class QWindow;

// Native Wayland relative pointer capture using zwp_pointer_constraints_v1
// (pointer lock) and zwp_relative_pointer_v1. This avoids QCursor::setPos(),
// which is a no-op under Wayland, and keeps receiving unbounded deltas even
// when the real pointer reaches a screen edge.
class WaylandMouseCapture : public QObject
{
    Q_OBJECT

public:
    explicit WaylandMouseCapture(QObject *parent = nullptr);
    ~WaylandMouseCapture() override;

    static bool platformIsWayland();

    bool isSupported();
    bool start(QWindow *window);
    void stop();
    bool isCaptured() const;
    QString backendName() const;

signals:
    void relativeMotion(double dx, double dy);
    void pointerLocked();
    void captureLost(const QString &reason);

private:
    class Private;
    Private *d = nullptr;
};
