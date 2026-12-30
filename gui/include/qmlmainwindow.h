#pragma once

#include "streamsession.h"
#include "settings.h"

#include <QMutex>
#include <QAtomicInteger>
#include <QElapsedTimer>
#include <QRectF>
#include <QSet>
#include <QWindow>
#include <QQuickWindow>
#include <QLoggingCategory>
#include <deque>
#include <atomic>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext_vulkan.h>
#include <libplacebo/opengl.h>
#include <libplacebo/options.h>
#include <libplacebo/vulkan.h>
#include <libplacebo/renderer.h>
#include <libplacebo/shaders/custom.h>
#include <libplacebo/utils/frame_queue.h>
#include <libplacebo/log.h>
#include <libplacebo/cache.h>
}

#include <vulkan/vulkan.h>
#if defined(Q_OS_LINUX)
#include <xcb/xcb.h>
#include <vulkan/vulkan_xcb.h>
#include <vulkan/vulkan_wayland.h>
#elif defined(Q_OS_MACOS)
#include <vulkan/vulkan_metal.h>
#elif defined(Q_OS_WIN)
#include <vulkan/vulkan_win32.h>
#endif

Q_DECLARE_LOGGING_CATEGORY(chiakiGui);

class Settings;
class StreamSession;
class QmlBackend;
class QOffscreenSurface;
class QOpenGLContext;
class QOpenGLFramebufferObject;
class QWidget;
class QLabel;
class QVBoxLayout;
class QHBoxLayout;
class QFrame;
class QSystemTrayIcon;
class QMenu;
class QAction;
class QLocalServer;
class QSocketNotifier;
class StatsOverlayWidget;
class BufferedPlaybackPacerThread;
class DeferredPresentPacerThread;
class DeferredSwapThread;
class WaylandMouseCapture;
class QKeyEvent;
class QWheelEvent;

class QmlMainWindow : public QWindow
{
    Q_OBJECT
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY hasVideoChanged)
    Q_PROPERTY(int droppedFrames READ droppedFrames NOTIFY droppedFramesChanged)
    Q_PROPERTY(bool keepVideo READ keepVideo WRITE setKeepVideo NOTIFY keepVideoChanged)
    Q_PROPERTY(bool loadingTransitionComplete READ loadingTransitionComplete NOTIFY loadingTransitionCompleteChanged)
    Q_PROPERTY(VideoMode videoMode READ videoMode WRITE setVideoMode NOTIFY videoModeChanged)
    Q_PROPERTY(float ZoomFactor READ zoomFactor WRITE setZoomFactor NOTIFY zoomFactorChanged)
    Q_PROPERTY(VideoPreset videoPreset READ videoPreset WRITE setVideoPreset NOTIFY videoPresetChanged)
    Q_PROPERTY(bool directStream READ directStream NOTIFY directStreamChanged)
    Q_PROPERTY(int runtimeRendererBackend READ runtimeRendererBackend CONSTANT)
    Q_PROPERTY(double queueDepthAverage READ queueDepthAverage NOTIFY queueDepthAverageChanged)
    Q_PROPERTY(double pendingFrameAge READ pendingFrameAge NOTIFY pendingFrameAgeChanged)
    Q_PROPERTY(double videoFps READ videoFps NOTIFY videoFpsChanged)
    Q_PROPERTY(bool splitCropEnabled READ splitCropEnabled WRITE setSplitCropEnabled NOTIFY splitCropEnabledChanged)
    Q_PROPERTY(QRectF splitCropRect READ splitCropRect WRITE setSplitCropRect NOTIFY splitCropRectChanged)
    Q_PROPERTY(bool splitCropFill READ splitCropFill WRITE setSplitCropFill NOTIFY splitCropFillChanged)
    Q_PROPERTY(double splitVerticalStretch READ splitVerticalStretch WRITE setSplitVerticalStretch NOTIFY splitVerticalStretchChanged)
    Q_PROPERTY(bool splitPickerOpen READ splitPickerOpen WRITE setSplitPickerOpen NOTIFY splitPickerOpenChanged)
    Q_PROPERTY(QVariantList splitCropPresets READ splitCropPresets NOTIFY splitCropPresetsChanged)
    Q_PROPERTY(bool splitPeekActive READ splitPeekActive NOTIFY splitPeekActiveChanged)
    Q_PROPERTY(bool sessionParked READ sessionParked NOTIFY sessionParkedChanged)
    Q_PROPERTY(bool sessionParkedOverlayVisible READ sessionParkedOverlayVisible NOTIFY sessionParkedChanged)
    Q_PROPERTY(bool sessionEndedWhileParked READ sessionEndedWhileParked NOTIFY sessionParkedChanged)
    Q_PROPERTY(QString endedWhileParkedMessage READ endedWhileParkedMessage NOTIFY endedWhileParkedChanged)
    Q_PROPERTY(bool mouseToStickCaptured READ mouseToStickCaptured NOTIFY mouseToStickDebugChanged)
    Q_PROPERTY(QString mouseToStickBackend READ mouseToStickBackend NOTIFY mouseToStickDebugChanged)
    Q_PROPERTY(QString mouseToStickDebugText READ mouseToStickDebugText NOTIFY mouseToStickDebugChanged)

public:
    enum class UpdateRequestReason {
        Unknown,
        SceneChanged,
        RenderRequested,
        Timer,
        QueueStoredFrame,
        QueueReset,
        PendingFrame,
        Replay,
        PlaceboReset,
        FinalizePending,
        NoSwapchain,
        VSync
    };
    Q_ENUM(UpdateRequestReason);

    enum class VideoMode {
        Normal,
        Stretch,
        Zoom
    };
    Q_ENUM(VideoMode);

    enum class VideoPreset {
        Fast,
        Default,
        HighQuality,
        HighQualitySpatial,
        HighQualityAdvancedSpatial,
        Custom
    };
    Q_ENUM(VideoPreset);

    QmlMainWindow(Settings *settings,  bool exit_app_on_stream_exit = false);
    QmlMainWindow(const StreamSessionConnectInfo &connect_info);
    ~QmlMainWindow();
    void updateWindowType(WindowType type);
    void setSettings(Settings *new_settings);

    bool hasVideo() const;
    int droppedFrames() const;
    void increaseDroppedFrames();

    bool directStream() const;
    int runtimeRendererBackend() const { return static_cast<int>(render_backend); }
    bool loadingTransitionComplete() const { return loading_transition_complete.loadAcquire() != 0; }

    bool keepVideo() const;
    void setKeepVideo(bool keep);

    VideoMode videoMode() const;
    void setVideoMode(VideoMode mode);

    float zoomFactor() const;
    void setZoomFactor(float factor);

    bool splitCropEnabled() const;
    void setSplitCropEnabled(bool enabled);
    QRectF splitCropRect() const;
    void setSplitCropRect(const QRectF &rect);
    bool splitCropFill() const;
    void setSplitCropFill(bool fill);
    double splitVerticalStretch() const;
    void setSplitVerticalStretch(double stretch);
    Q_INVOKABLE double splitVerticalStretchHeightPercent(qreal x, qreal y, qreal width, qreal height, bool fill, double stretch) const;
    bool splitPickerOpen() const;
    void setSplitPickerOpen(bool open);
    Q_INVOKABLE void applySplitCropRegion(qreal x, qreal y, qreal width, qreal height, bool fill, double stretch);
    QVariantList splitCropPresets() const;
    Q_INVOKABLE bool applySplitCropPreset(int index);
    Q_INVOKABLE int saveSplitCropPreset(const QString &name, qreal x, qreal y, qreal width, qreal height, bool fill, double stretch);
    Q_INVOKABLE bool updateSplitCropPreset(int index, qreal x, qreal y, qreal width, qreal height, bool fill, double stretch);
    Q_INVOKABLE bool renameSplitCropPreset(int index, const QString &name);
    Q_INVOKABLE bool deleteSplitCropPreset(int index);
    Q_INVOKABLE int restoreStarterSplitCropPresets();
    Q_INVOKABLE void cycleSplitCropPreset();
    Q_INVOKABLE void toggleSplitCrop();
    bool splitPeekActive() const;
    void setSplitPeekActive(bool active);
    void handleControllerCropShortcut();

    double queueDepthAverage() const;
    double pendingFrameAge() const;
    double videoFps() const { return video_fps; }
    QString describePlaceboDiscardReason(qint64 now_us) const;

    bool amdCard() const;
    bool nvidiaCard() const;
    bool wasMaximized() const { return was_maximized; };
    bool isWindowAdjustable() const { return is_window_adjustable; }
    void setWindowAdjustable(bool adjustable) { is_window_adjustable = adjustable; }

    void fullscreenTime();
    void normalTime();

    bool isStreamWindowAdjustable() { return is_stream_window_adjustable; }
    void setStreamWindowAdjustable(bool adjustable) { is_stream_window_adjustable = adjustable; }

    QmlBackend *getBackend();

    VideoPreset videoPreset() const;
    void setVideoPreset(VideoPreset mode);

    Q_INVOKABLE void grabInput();
    Q_INVOKABLE void releaseInput();
    Q_INVOKABLE void showToast(const QString &message);
    Q_INVOKABLE void requestOverlayUpdate();
    Q_INVOKABLE void setOverlayInteractionActive(bool active);
    Q_INVOKABLE void setStatsOverlayActive(bool active);
    Q_INVOKABLE void noteLoadingTransitionComplete();
    Q_INVOKABLE void presentStartupWarmupFrame(unsigned width, unsigned height, bool hdr);
    Q_INVOKABLE void parkSession();
    Q_INVOKABLE void resumeSession();
    Q_INVOKABLE void openDangerZoneDialog();
    Q_INVOKABLE void setDangerZoneDialogOpen(bool open);
    Q_INVOKABLE void terminateSessionDangerZone(bool sleepConsole, bool exitAfter = false);
    Q_INVOKABLE void forceExitApplication();
    Q_INVOKABLE void requestQuitApplication();
    Q_INVOKABLE bool hasLiveActiveSession() const;
    Q_INVOKABLE void clearEndedWhileParkedMessage();
    bool sessionParked() const { return session_parked.loadAcquire() != 0; }
    bool sessionParkedOverlayVisible() const { return sessionParked() && !parked_tray_available; }
    bool sessionEndedWhileParked() const { return session_ended_while_parked; }
    QString endedWhileParkedMessage() const { return ended_while_parked_message; }
    bool mouseToStickCaptured() const { return mouse_stick_captured; }
    QString mouseToStickBackend() const { return mouse_stick_backend_name; }
    QString mouseToStickDebugText() const { return mouse_stick_debug_text; }
    static QString instanceSocketPath();
    void handleParkedSessionEnded(bool userInitiated);
    void finishDangerZoneTermination(bool exitAfter);
    void armVerbosePlaceboQuietWindow();
    bool startupWarmupFrameActive() const { return startup_warmup_frame_active; }

public slots:
    void resetPlaceboQueue();
    void schedulePlaceboReset();
    void queuePlaceboReset(bool preserve_timeline);

    void updatePlacebo();
    void updateVSync();
    void updateVulkanDeferredSwap();
    void show();
    void presentFrame(ChiakiFfmpegFrame frame, int32_t frames_lost, qint64 decoder_delivery_us = 0);

    AVBufferRef *vulkanHwDeviceCtx();

signals:
    void hasVideoChanged();
    void droppedFramesChanged();
    void keepVideoChanged();
    void videoModeChanged();
    void zoomFactorChanged();
    void videoPresetChanged();
    void menuRequested();
    void directStreamChanged();
    void queueDepthAverageChanged();
    void pendingFrameAgeChanged();
    void videoFpsChanged();
    void loadingTransitionCompleteChanged();
    void statsOverlayActiveChanged();
    void splitCropEnabledChanged();
    void splitCropRectChanged();
    void splitCropFillChanged();
    void splitVerticalStretchChanged();
    void splitPickerOpenChanged();
    void splitCropPresetsChanged();
    void splitPeekActiveChanged();
    void sessionParkedChanged();
    void endedWhileParkedChanged();
    void mouseToStickDebugChanged();
    void dangerZoneDialogRequested();
    void toastRequested(const QString &message);

private:
    friend class BufferedPlaybackPacerThread;
    friend class DeferredPresentPacerThread;
    friend class DeferredSwapThread;

    struct PendingFrameEntry;

    bool makeOpenGLContextCurrent();
    void doneOpenGLContextCurrent();

    void init(Settings *settings, bool exit_app_on_stream_exit = false);
    pl_gpu placeboGpu() const;
    void update();
    void scheduleUpdate(bool force = false);
    void scheduleUpdate(bool force, UpdateRequestReason reason);
    void scheduleBufferedUpdate();
    void scheduleBufferedUpdate(UpdateRequestReason reason);
    void updateStatsOverlayGeometry();
    bool statsOverlayActive() const { return stats_overlay_visible; }
    void armQuickNeedSync(const char *reason);
    void scheduleRenderIfBacklog(UpdateRequestReason reason = UpdateRequestReason::PendingFrame);
    void handleBufferedPlaybackWake(qint64 timer_fire_us);
    void completeStartupVideoVisibility(quint64 generation);
    bool throttleFramePresentation(double interval_s);
    void handleDeferredPresentWake(qint64 timer_fire_us);
    bool enqueueDeferredSwap(qint64 submit_begin_us,
                             int queue_depth_at_submit,
                             int depth_limit,
                             bool pending_frame_waiting,
                             bool pending_overflow_waiting,
                             qint64 present_interval_us,
                             qint64 present_submit_interval_us);
    void finalizeDeferredPresentIfIdle();
    void processDeferredSwapTask(qint64 submit_begin_us,
                                 int queue_depth_at_submit,
                                 int depth_limit,
                                 bool pending_frame_waiting,
                                 bool pending_overflow_waiting,
                                 qint64 present_interval_us,
                                 qint64 present_submit_interval_us);
    void drainDeferredSwaps();
    void setStreamMaxFPS(unsigned int max_fps);
    void createSwapchain();
    void destroySwapchain();
    void resizeSwapchain();
    void updateSwapchain();
    void destroySupersample2xTarget();
    bool ensureSupersample2xTarget(int width, int height);
    void drainRenderThread();
    void sync();
    void beginFrame();
    void endFrame();
    void render();
    // Clears the Vulkan startup marker once Vulkan has presented a frame; callable from any thread
    void confirmVulkanStartup();
    void handleVulkanDeviceLost(const QString &reason);
    void handleVulkanRendererFallback(const QString &title, const QString &message, const QString &fallback_reason);
    void applyPendingFrame();
    void queuePendingFrameRelease();
    bool applyPendingFrameIfQueueHasCapacity();
    bool hasPendingFrame() const;
    bool hasPendingFrameOverflow();
    bool pendingFrameOverflowEnabled() const;
    int effectiveQueueDepthLimit() const;
    int pendingFrameOverflowLimit(int submission_depth_limit) const;
    void clearPendingFrameStateLocked();
    void prunePendingFramesBeforeLocked(double cutoff_pts);
    void insertPendingOverflowLocked(PendingFrameEntry entry);
    bool takePendingFrameLocked(PendingFrameEntry &entry);
    bool dropPendingFrameLocked();
    void resetQueueDepthTracking();
    bool promotePendingFrameFromOverflowLocked();
    bool storePendingFrame(ChiakiFfmpegFrame &frame, bool take_ownership = false, bool synthetic_warmup = false);
    bool storeResetSeedFrame(const AVFrame *frame, double pts, float duration, quint64 generation);
    bool storeResetSeedFromPendingFrame(quint64 generation);
    bool cloneNewestPendingFrameLocked(AVFrame *&clone, double &pts, float &duration, uint64_t *stored_us = nullptr);
    bool applyKeptFrameSnapshot();
    bool applyResetSeedFrame(quint64 generation);
    bool queueStoredFrame(AVFrame *frame, double pts, float duration,
                          void (*discard_cb)(const struct pl_source_frame *),
                          bool synthetic_warmup = false);
    void refreshPendingFrameAge();
    void snapshotPendingFrame();
    bool handleShortcut(QKeyEvent *event);
    bool handleSplitPeekKey(QKeyEvent *event);
    bool textInputHasFocus() const;
    void startMouseToStickCapture();
    void releaseMouseToStickCapture(const char *reason);
    void resetMouseToStickState();
    bool handleMouseToStickEvent(QMouseEvent *mouse_event);
    bool handleMouseToStickWheel(QWheelEvent *wheel_event);
    bool handleBO3KeyEvent(QKeyEvent *event);
    void suppressMouseToStickModifiers();
    void handleWaylandRelativeMotion(double dx, double dy);
    void updateMouseToStickMotion(const QPointF &delta);
    void tickMouseToStick();
    void rebuildBO3State();
    void applyMouseToStickState();
    void updateMouseToStickDebugText(bool force = false);
    void updateTrayActions();
    void resumeSessionInternal(bool show_resume_toast);
    void showWindowAndRaise();
    void restoreMainWindowGeometry();
    void restoreParkedSessionState(bool clear_input);
    void nudgeSplitVerticalStretch(double delta);
    void setEndedWhileParkedMessage(const QString &message);
    void showEndedWhileParkedNotice();
    bool isParkedWindowHiddenOrMinimized() const;
    void cleanupParkedRenderState();
    void startInstanceServer();
    void cleanupInstanceServer();
    void handleInstanceConnection();
    void ensureTrayIcon();
    void destroyTrayIcon();
    void updateParkedWindowTitle(bool ended);
    void requestSystemShutdown(const QString &reason);
    void maybeAutoResumeParkedWindow();
    bool isRecentParkTransition() const;
    bool event(QEvent *event) override;
    QObject *focusObject() const override;
    void updateQueueDepthAverage(int depth);
    void updatePendingFrameAge(double age);
    void snapshotLastFrame(AVFrame *frame, double pts, float duration, bool take_ownership = false);
    void clearSnapshotFrame();
    bool hasBufferedWork();
    bool enqueueKeptFrame(double queue_pts_origin_hint, bool deinterlace_enabled, double &used_origin);
    double queuePtsOriginCached() const;
    void setQueuePtsOriginCached(double queue_pts_origin);
    const struct pl_filter_config *effectiveFrameMixerConfig(const struct pl_render_params *render_params = nullptr) const;
    bool effectiveFrameMixerEnabled(const struct pl_render_params *render_params = nullptr) const;
    bool configuredFrameMixerEnabledForScheduling() const;
    bool has_video = false;
    struct pl_queue_params qparams;
    struct pl_frame_mix frame_mix;
    // frame_mix points at frames owned by placebo_queue, and pl_queue_reset frees them, so
    // render() marks the mix in use until it returns; both guarded by placebo_state_mutex
    bool frame_mix_in_use = false;
    // A timestamp rollback that arrived while frame_mix was in use; the next stored frame resets
    // the queue for it. Guarded by placebo_state_mutex
    bool queue_rollback_pending = false;
    quint64 placebo_queue_resets = 0;
    // Direct rendering retains the displayed mapping and replaces only pending input.
    bool bypass_frame_queue = true;
    QMutex direct_frame_mutex;
    AVFrame *direct_pending_frame = nullptr;
    struct pl_frame direct_frame = {};
    QAtomicInteger<int> direct_frame_reset = 0;
    uint64_t ts_start = 0;
    double queue_pts_origin = -1.0;
    double newest_queued_frame_pts = -1.0;
    bool playback_started = false;
    bool preserve_playback_timeline = false;
    bool was_maximized = false;
    bool amd_card = false;
    bool nvidia_card = false;
    bool direct_stream = false;
    std::atomic<qint64> queue_pts_origin_cached_us = -1;
    uint64_t next_frame_target_us = 0;
    double last_throttle_interval_s = 0.0;
    QAtomicInteger<int> present_backpressure_active = 0;
    QAtomicInteger<int> present_pace_timer_rearm = 0;
    QAtomicInteger<int> present_pacing_reset_pending = 0;
    QAtomicInteger<int> ui_priority_update_pending = 0;
    QAtomicInteger<int> overlay_interaction_active = 0;
    bool keep_video = false;
    RenderBackend render_backend = RenderBackend::Vulkan;
    int grab_input = 0;
    int dropped_frames = 0;
    bool is_window_adjustable = false;
    bool is_stream_window_adjustable = false;
    QAtomicInteger<int> dropped_frames_current = 0;
    bool going_full = false;
    VideoMode video_mode = VideoMode::Normal;
    float zoom_factor = 0;
    VideoPreset video_preset = VideoPreset::HighQuality;
    Settings *settings = {};

    // Native split-screen region crop state. Guarded because the GUI thread
    // edits it while the render thread snapshots it for each frame.
    mutable QMutex split_crop_mutex;
    bool split_crop_enabled = false;   // always starts false for clean menus
    QRectF split_crop_rect = QRectF(0.25, 0.50, 0.50, 0.50); // bottom 16:9 center
    bool split_crop_fill = false;      // false = fit + vertical stretch, true = fill/stretch
    double split_vertical_stretch = 1.0; // 1.00..2.00 vertical stretch relative to fit
    bool split_picker_open = false;    // picker shows full uncropped frame
    bool split_peek_active = false;    // hold-to-peek temporarily shows full uncropped frame

    QmlBackend *backend = {};
    StreamSession *session = {};
    AVBufferRef *vulkan_hw_dev_ctx = nullptr;
    std::atomic<double> queue_depth_average{0.0};
    QAtomicInteger<int> queue_depth_cached = 0;
    double pending_frame_age = 0.0;
    double video_fps = 0.0;
    qint64 video_fps_window_start_us = 0;
    quint64 video_fps_frame_count = 0;

    // Experimental mouse-to-right-stick capture state (GUI thread only).
    bool mouse_stick_captured = false;
    bool mouse_stick_wayland = false;
    bool mouse_stick_native_wayland = false;
    bool mouse_stick_last_valid = false;
    QPointF mouse_stick_last_pos;
    QPointF mouse_stick_pending_delta;
    qint64 mouse_stick_last_tick_us = 0;
    // Smoothed normalized 2D mouse velocity (before Y/ADS/curve/anti-deadzone mapping).
    double mouse_stick_x = 0.0;
    double mouse_stick_y = 0.0;
    int16_t mouse_stick_left_x = 0;
    int16_t mouse_stick_left_y = 0;
    int16_t mouse_stick_right_x = 0;
    int16_t mouse_stick_right_y = 0;
    uint8_t mouse_stick_l2 = 0;
    uint8_t mouse_stick_r2 = 0;
    uint32_t mouse_stick_buttons = 0;
    QSet<int> bo3_held_keys;
    bool bo3_middle_mouse_held = false;
    bool mouse_stick_wheel_triangle = false;
    QTimer *mouse_stick_tick_timer = nullptr;
    QTimer *mouse_stick_wheel_triangle_timer = nullptr;
    WaylandMouseCapture *wayland_mouse_capture = nullptr;
    QString mouse_stick_backend_name;
    QString mouse_stick_debug_text;
    double mouse_stick_debug_dx = 0.0;
    double mouse_stick_debug_dy = 0.0;
    double mouse_stick_debug_r_in = 0.0;
    double mouse_stick_debug_out_x = 0.0;
    double mouse_stick_debug_out_y = 0.0;
    qint64 mouse_stick_debug_last_emit_us = 0;

    // Park / keep-alive state.
    QAtomicInteger<int> session_parked{0};
    bool session_ended_while_parked = false;
    bool pending_ended_while_parked_notice = false;
    QString ended_while_parked_message;
    bool parked_prev_game_audio_muted = false;
    bool parked_prev_spectator_mode = false;
    bool parked_window_minimized = false;
    bool parked_window_hiding = false;
    bool parked_tray_available = false;
    QElapsedTimer parked_transition_timer;
    Qt::WindowStates parked_previous_window_state = Qt::WindowNoState;
    QString unparked_window_title;
    bool force_quit = false;
    bool shutdown_requested = false;
    bool danger_zone_dialog_open = false;
    uint64_t last_controller_crop_toggle_us = 0;
    QSystemTrayIcon *tray_icon = nullptr;
    QMenu *tray_menu = nullptr;
    QAction *tray_resume_action = nullptr;
    QAction *tray_toggle_crop_action = nullptr;
    QAction *tray_cycle_crop_action = nullptr;
    QAction *tray_terminate_action = nullptr;
    QLocalServer *instance_server = nullptr;
    QSocketNotifier *shutdown_signal_notifier = nullptr;
    uint64_t last_placebo_reset_ts = 0;
    uint64_t pending_frame_stored_us = 0;
    mutable QMutex pending_frame_age_mutex;
    bool startup_warmup_preserve_next_session_change = false;

    pl_cache placebo_cache = {};
    pl_log placebo_log = {};
    pl_vk_inst placebo_vk_inst = {};
    pl_vulkan placebo_vulkan = {};
    pl_opengl placebo_opengl = {};
    pl_swapchain placebo_swapchain = {};
    pl_renderer placebo_renderer = {};
    pl_queue placebo_queue = {};
    std::array<pl_tex, 8> placebo_tex{};
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    int vk_decode_queue_index = -1;
    QSize swapchain_size;
    QThread *render_thread = {};
    bool owns_render_thread = false;
    QMutex render_schedule_mutex;
    QMutex placebo_state_mutex;
    QMutex placebo_swapchain_mutex;
    bool render_scheduled = false;
    bool render_pending = false;
    QAtomicInteger<int> render_pending_during_cycle = 0;
    QAtomicInteger<int> last_update_request_reason = 0;
    QAtomicInteger<int> queue_stored_frame_pending = 0;
    QAtomicInteger<int> pending_frame_submission_active = 0;
    QMutex pending_frame_mutex;
    struct PendingFrameEntry {
        AVFrame *frame = nullptr;
        double pts = 0.0;
        float duration = 0.0f;
        double queue_origin = 0.0;
        uint64_t stored_us = 0;
        bool synthetic_warmup = false;
    };
    AVFrame *pending_frame = nullptr;
    std::deque<PendingFrameEntry> pending_frame_overflow;
    bool pending_frame_synthetic_warmup = false;
    double pending_pts = 0.0;
    float pending_duration = 0.0f;
    double pending_frame_queue_origin = 0.0;
    QAtomicInteger<int> pending_frame_present = 0;
    QAtomicInteger<int> pending_frame_release_queued = 0;
    QAtomicInteger<qint64> pending_frame_release_queued_us = 0;
    QMutex reset_seed_mutex;
    AVFrame *reset_seed_frame = nullptr;
    double reset_seed_pts = 0.0;
    float reset_seed_duration = 0.0f;
    quint64 reset_seed_generation = 0;
    QAtomicInteger<quint64> snapshot_generation = 0;
    QAtomicInteger<quint64> pending_reset_snapshot_generation = 0;
    QAtomicInteger<quint64> last_reset_snapshot_generation = 0;
    QAtomicInteger<int> stream_session_active = 0;
    QMutex kept_frame_mutex;
    AVFrame *kept_frame = nullptr;
    double kept_frame_pts = 0.0;
    float kept_frame_duration = 0.0f;
    AVFrame *fallback_frame = nullptr;
    QAtomicInteger<int> swapchain_recreate_pending = 0;
    QAtomicInteger<int> vulkan_device_lost = 0;
    QAtomicInteger<int> renderer_cache_flush_pending = 0;
    QAtomicInteger<int> placebo_reset_pending = 0;
    QAtomicInteger<int> placebo_reset_preserve_timeline = 0;
    QAtomicInteger<int> reset_seed_capture_active = 0;
    QAtomicInteger<quint64> reset_seed_capture_generation = 0;
    QAtomicInteger<quint64> placebo_reset_throttle_generation = 0;
    QAtomicInteger<int> render_active = 0;
    QAtomicInteger<int> deferred_present_in_flight = 0;
    QAtomicInteger<int> startup_video_visible_pending = 0;
    QAtomicInteger<int> startup_first_real_frame_queued_pending_visibility = 0;
    QAtomicInteger<int> loading_transition_complete = 0;
    QAtomicInteger<int> startup_video_visible_refresh_pending = 0;
    QAtomicInteger<int> stats_overlay_active = 0;
    StatsOverlayWidget *stats_overlay_widget = nullptr;
    bool stats_overlay_visible = false;
    QAtomicInteger<quint64> startup_video_visible_generation = 0;
    bool startup_warmup_frame_active = false;
    bool vulkan_deferred_swap_enabled = false;
    bool present_vsync_enabled = true;

    QVulkanInstance *qt_vk_inst = {};
    QOpenGLContext *qt_gl_context = {};
    QOffscreenSurface *qt_gl_offscreen_surface = {};
    QQmlEngine *qml_engine = {};
    QQuickWindow *quick_window = {};
    QQuickRenderControl *quick_render = {};
    QQuickItem *quick_item = {};
    BufferedPlaybackPacerThread *buffered_pace_thread = {};
    DeferredPresentPacerThread *present_pace_thread = {};
    DeferredSwapThread *deferred_swap_thread = {};
    VkFormat quick_vk_format = VK_FORMAT_UNDEFINED;
    pl_tex quick_tex = {};
    QOpenGLFramebufferObject *quick_fbo = {};
    VkSemaphore quick_sem = VK_NULL_HANDLE;
    uint64_t quick_sem_value = 0;
    VkImage quick_vk_image = VK_NULL_HANDLE;
    bool quick_frame = false;
    QAtomicInteger<int> quick_need_sync = 0;
    QAtomicInteger<int> quick_need_render = 0;
    qint64 quick_begin_wait_last_us = 0;
    int quick_render_skip_next = 0;
    QAtomicInteger<int> update_pending = 0;
    QAtomicInteger<int> schedule_frame_mixer_active = 0;
    double source_frame_interval_ms = 16.6667;
    double stream_configured_frame_interval_ms = 16.6667;
    QAtomicInteger<qint64> last_schedule_update_us = 0;
    QAtomicInteger<qint64> last_render_dispatch_us = 0;
    QAtomicInteger<qint64> last_render_entry_us = 0;
    QAtomicInteger<qint64> last_render_idle_us = 0;
    QAtomicInteger<qint64> last_swap_return_us = 0;
    QAtomicInteger<qint64> last_present_complete_us = 0;
    QAtomicInteger<qint64> last_present_target_us = 0;
    QAtomicInteger<qint64> last_present_wakeup_target_us = 0;
    QAtomicInteger<qint64> swap_to_start_gap_estimate_us = 0;
    QAtomicInteger<qint64> start_frame_block_estimate_us = 0;
    QAtomicInteger<qint64> render_submit_estimate_us = 0;
    QAtomicInteger<int> surface_create_failures = 0;
    qint64 surface_create_failure_first_us = 0;
    QAtomicInteger<int> swapchain_start_failures = 0;
    qint64 swapchain_start_failure_first_us = 0;
    QAtomicInteger<int> buffered_timer_fired = 0;
    qint64 last_update_us = 0;
    qint64 next_buffered_update_us = 0;
    qint64 last_buffered_interval_us = 0;
    QString pending_renderer_fallback_reason;
    QAtomicInteger<int> vulkan_startup_confirmed = 0;
    VkPhysicalDeviceProperties vk_device_props = {};
    VkPhysicalDeviceDriverProperties vk_device_driver_props = {};
    pl_options renderparams_opts = {};
    bool renderparams_changed = false;
    const struct pl_hook *fsr_hook = nullptr;
    const struct pl_hook *fsr_force2x_hook = nullptr;
    const struct pl_hook *fsrcnnx_hook_8 = nullptr;
    const struct pl_hook *fsrcnnx_hook_16 = nullptr;
    const struct pl_hook *fsrcnnx_force2x_hook_8 = nullptr;
    const struct pl_hook *fsrcnnx_force2x_hook_16 = nullptr;
    const struct pl_hook *rcas_hook = nullptr;
    pl_var_data *rcas_sharpness_param = nullptr;
    pl_tex supersample2x_tex = {};
    int supersample2x_width = 0;
    int supersample2x_height = 0;
    QString last_render_path_log;

    struct {
        PFN_vkGetDeviceProcAddr vkGetDeviceProcAddr;
#if defined(Q_OS_LINUX)
        PFN_vkCreateXcbSurfaceKHR vkCreateXcbSurfaceKHR;
        PFN_vkCreateWaylandSurfaceKHR vkCreateWaylandSurfaceKHR;
#elif defined(Q_OS_MACOS)
        PFN_vkCreateMetalSurfaceEXT vkCreateMetalSurfaceEXT;
#elif defined(Q_OS_WIN)
        PFN_vkCreateWin32SurfaceKHR vkCreateWin32SurfaceKHR;
#endif
        PFN_vkDestroySurfaceKHR vkDestroySurfaceKHR;
        PFN_vkWaitSemaphores vkWaitSemaphores;
        PFN_vkGetPhysicalDeviceQueueFamilyProperties vkGetPhysicalDeviceQueueFamilyProperties;
        PFN_vkGetPhysicalDeviceProperties2 vkGetPhysicalDeviceProperties2;
    } vk_funcs;

    friend class QmlBackend;
};
