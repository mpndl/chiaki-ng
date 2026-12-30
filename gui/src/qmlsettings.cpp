#include "qmlsettings.h"
#include "sessionlog.h"

#include <QSet>
#include <QKeySequence>
#include <QFutureWatcher>
#include <QtConcurrentRun>
#include <QLoggingCategory>
#include <QStandardPaths>
#include <QFileDialog>
#include <QApplication>
#include <QCoreApplication>
#include <QProcess>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/hwcontext.h>
#include <SDL.h>
}

static bool codecSupportsHwDevice(enum AVCodecID codec_id, AVHWDeviceType type)
{
    const AVCodec *codec = avcodec_find_decoder(codec_id);
    if (!codec)
        return false;

    for (int i = 0;; i++) {
        const AVCodecHWConfig *config = avcodec_get_hw_config(codec, i);
        if (!config)
            return false;
        if ((config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) && config->device_type == type)
            return true;
    }
}

static bool hwDecoderRuntimeAvailable(const QString &name)
{
    const QByteArray name_utf8 = name.toUtf8();
    const AVHWDeviceType type = av_hwdevice_find_type_by_name(name_utf8.constData());
    if (type == AV_HWDEVICE_TYPE_NONE)
        return false;

    // CUDA can be compiled into FFmpeg even when the runtime driver/device is unusable,
    // or the h264/hevc decoders were built without a CUDA hwconfig.
    if (type == AV_HWDEVICE_TYPE_CUDA) {
        AVBufferRef *hw_device_ctx = nullptr;
        const int err = av_hwdevice_ctx_create(&hw_device_ctx, type, nullptr, nullptr, 0);
        if (hw_device_ctx)
            av_buffer_unref(&hw_device_ctx);
        if (err < 0)
            return false;
        return codecSupportsHwDevice(AV_CODEC_ID_H264, type)
            && codecSupportsHwDevice(AV_CODEC_ID_HEVC, type);
    }

    return true;
}

QmlSettings::QmlSettings(Settings *settings, QObject *parent)
    : QObject(parent)
    , settings(settings)
{
    if (settings->GetLogVerbose())
        QLoggingCategory::setFilterRules(QStringLiteral("chiaki.gui.debug=true"));

    connect(settings, &Settings::RegisteredHostsUpdated, this, &QmlSettings::registeredHostsChanged);
    connect(settings, &Settings::ProfilesUpdated, this, &QmlSettings::profilesChanged);
}

bool QmlSettings::remotePlayAsk() const
{
    return settings->GetRemotePlayAsk();
}

void QmlSettings::setRemotePlayAsk(bool asked)
{
    settings->SetRemotePlayAsk(asked);
    emit remotePlayAskChanged();
}

bool QmlSettings::addSteamShortcutAsk() const
{
    return settings->GetAddSteamShortcutAsk();
}

void QmlSettings::setAddSteamShortcutAsk(bool asked)
{
    settings->SetAddSteamShortcutAsk(asked);
    emit addSteamShortcutAskChanged();
}

bool QmlSettings::hideCursor() const
{
    return settings->GetHideCursor();
}

void QmlSettings::setHideCursor(bool enabled)
{
    settings->SetHideCursor(enabled);
    emit hideCursorChanged();
}

bool QmlSettings::showStreamStats() const
{
    return settings->GetShowStreamStats();
}

void QmlSettings::setShowStreamStats(bool enabled)
{
    settings->SetShowStreamStats(enabled);
    emit showStreamStatsChanged();
}

bool QmlSettings::compactStatsEnabled() const
{
    return settings->GetCompactStatsEnabled();
}

void QmlSettings::setCompactStatsEnabled(bool enabled)
{
    settings->SetCompactStatsEnabled(enabled);
    emit compactStatsEnabledChanged();
}

bool QmlSettings::autoReconnectEnabled() const
{
    return settings->GetAutoReconnectEnabled();
}

void QmlSettings::setAutoReconnectEnabled(bool enabled)
{
    settings->SetAutoReconnectEnabled(enabled);
    emit autoReconnectEnabledChanged();
}

bool QmlSettings::streamerMode() const
{
    return settings->GetStreamerMode();
}

void QmlSettings::setStreamerMode(bool enabled)
{
    settings->SetStreamerMode(enabled);
    emit streamerModeChanged();
}

bool QmlSettings::brotherSafeDisconnect() const
{
    return settings->GetBrotherSafeDisconnect();
}

void QmlSettings::setBrotherSafeDisconnect(bool enabled)
{
    settings->SetBrotherSafeDisconnect(enabled);
    emit brotherSafeDisconnectChanged();
}

bool QmlSettings::disableControllerStreamMenuShortcut() const
{
    return settings->GetDisableControllerStreamMenuShortcut();
}

void QmlSettings::setDisableControllerStreamMenuShortcut(bool enabled)
{
    settings->SetDisableControllerStreamMenuShortcut(enabled);
    emit disableControllerStreamMenuShortcutChanged();
}

float QmlSettings::colorBrightness() const
{
    return settings->GetColorBrightness();
}

void QmlSettings::setColorBrightness(float brightness)
{
    settings->SetColorBrightness(brightness);
    emit colorBrightnessChanged();
}

float QmlSettings::colorContrast() const
{
    return settings->GetColorContrast();
}

void QmlSettings::setColorContrast(float contrast)
{
    settings->SetColorContrast(contrast);
    emit colorContrastChanged();
}

float QmlSettings::colorGamma() const
{
    return settings->GetColorGamma();
}

void QmlSettings::setColorGamma(float gamma)
{
    settings->SetColorGamma(gamma);
    emit colorGammaChanged();
}

float QmlSettings::colorSaturation() const
{
    return settings->GetColorSaturation();
}

void QmlSettings::setColorSaturation(float saturation)
{
    settings->SetColorSaturation(saturation);
    emit colorSaturationChanged();
}

void QmlSettings::resetColorAdjustments()
{
    settings->ResetColorAdjustments();
    emit colorBrightnessChanged();
    emit colorContrastChanged();
    emit colorGammaChanged();
    emit colorSaturationChanged();
    emit rcasSharpnessChanged();
    emit enhanceVibranceChanged();
    emit enhanceShadowBoostChanged();
    emit enhanceClarityChanged();
    emit enhanceHighlightRolloffChanged();
    emit placeboChanged();
}

float QmlSettings::rcasSharpness() const
{
    return settings->GetRcasSharpness();
}

void QmlSettings::setRcasSharpness(float sharpness)
{
    settings->SetRcasSharpness(sharpness);
    emit rcasSharpnessChanged();
    emit placeboChanged();
}

float QmlSettings::enhanceVibrance() const
{
    return settings->GetEnhanceVibrance();
}

void QmlSettings::setEnhanceVibrance(float vibrance)
{
    settings->SetEnhanceVibrance(vibrance);
    emit enhanceVibranceChanged();
    emit placeboChanged();
}

float QmlSettings::enhanceShadowBoost() const
{
    return settings->GetEnhanceShadowBoost();
}

void QmlSettings::setEnhanceShadowBoost(float shadow_boost)
{
    settings->SetEnhanceShadowBoost(shadow_boost);
    emit enhanceShadowBoostChanged();
    emit placeboChanged();
}

float QmlSettings::enhanceClarity() const
{
    return settings->GetEnhanceClarity();
}

void QmlSettings::setEnhanceClarity(float clarity)
{
    settings->SetEnhanceClarity(clarity);
    emit enhanceClarityChanged();
    emit placeboChanged();
}

float QmlSettings::enhanceHighlightRolloff() const
{
    return settings->GetEnhanceHighlightRolloff();
}

void QmlSettings::setEnhanceHighlightRolloff(float rolloff)
{
    settings->SetEnhanceHighlightRolloff(rolloff);
    emit enhanceHighlightRolloffChanged();
    emit placeboChanged();
}

float QmlSettings::hapticOverride() const
{
    return settings->GetHapticOverride();
}

void QmlSettings::setHapticOverride(float override)
{
    settings->SetHapticOverride(override);
    emit hapticOverrideChanged();
}

int QmlSettings::audioVideoDisabled() const
{
    return static_cast<int>(settings->GetAudioVideoDisabled());
}

void QmlSettings::setAudioVideoDisabled(int disabled)
{
    settings->SetAudioVideoDisabled(static_cast<ChiakiDisableAudioVideo>(disabled));
    emit audioVideoDisabledChanged();
}

int QmlSettings::resolutionLocalPS4() const
{
    return settings->GetResolutionLocalPS4();
}

void QmlSettings::setResolutionLocalPS4(int resolution)
{
    settings->SetResolutionLocalPS4(static_cast<ChiakiVideoResolutionPreset>(resolution));
    emit resolutionLocalPS4Changed();
}

int QmlSettings::resolutionRemotePS4() const
{
    return settings->GetResolutionRemotePS4();
}

void QmlSettings::setResolutionRemotePS4(int resolution)
{
    settings->SetResolutionRemotePS4(static_cast<ChiakiVideoResolutionPreset>(resolution));
    emit resolutionRemotePS4Changed();
}

int QmlSettings::resolutionLocalPS5() const
{
    return settings->GetResolutionLocalPS5();
}

void QmlSettings::setResolutionLocalPS5(int resolution)
{
    settings->SetResolutionLocalPS5(static_cast<ChiakiVideoResolutionPreset>(resolution));
    emit resolutionLocalPS5Changed();
    emit qualityPresetStateChanged();
}

int QmlSettings::resolutionRemotePS5() const
{
    return settings->GetResolutionRemotePS5();
}

void QmlSettings::setResolutionRemotePS5(int resolution)
{
    settings->SetResolutionRemotePS5(static_cast<ChiakiVideoResolutionPreset>(resolution));
    emit resolutionRemotePS5Changed();
    emit qualityPresetStateChanged();
}

int QmlSettings::disconnectAction() const
{
    return static_cast<int>(settings->GetDisconnectAction());
}

void QmlSettings::setDisconnectAction(int action)
{
    settings->SetDisconnectAction(static_cast<DisconnectAction>(action));
    emit disconnectActionChanged();
}

int QmlSettings::suspendAction() const
{
    return static_cast<int>(settings->GetSuspendAction());
}

void QmlSettings::setSuspendAction(int action)
{
    settings->SetSuspendAction(static_cast<SuspendAction>(action));
    emit suspendActionChanged();
}

bool QmlSettings::logVerbose() const
{
    return settings->GetLogVerbose();
}

void QmlSettings::setLogVerbose(bool verbose)
{
    settings->SetLogVerbose(verbose);
    QLoggingCategory::setFilterRules(QStringLiteral("chiaki.gui.debug=%1").arg(verbose ? "true" : "false"));
    emit logVerboseChanged();
}

bool QmlSettings::logSanitize() const
{
    return settings->GetLogSanitize();
}

void QmlSettings::setLogSanitize(bool enabled)
{
    settings->SetLogSanitize(enabled);
    emit logSanitizeChanged();
}

bool QmlSettings::vSyncEnabled() const
{
    return settings->GetVSyncEnabled();
}

void QmlSettings::setVSyncEnabled(bool enabled)
{
    settings->SetVSyncEnabled(enabled);
    emit vSyncEnabledChanged();
}

int QmlSettings::rumbleHapticsIntensity() const
{
    return static_cast<int>(settings->GetRumbleHapticsIntensity());
}

void QmlSettings::setRumbleHapticsIntensity(int intensity)
{
    settings->SetRumbleHapticsIntensity(static_cast<RumbleHapticsIntensity>(intensity));
    emit rumbleHapticsIntensityChanged();
}

bool QmlSettings::iDROnFECFailureEnabled() const
{
    return settings->GetIDROnFECFailureEnabled();
}

void QmlSettings::setIDROnFECFailureEnabled(bool enabled)
{
    settings->SetIDROnFECFailureEnabled(enabled);
    emit iDROnFECFailureEnabledChanged();
}

bool QmlSettings::adaptiveReorderEnabled() const
{
    return settings->GetAdaptiveReorderEnabled();
}

void QmlSettings::setAdaptiveReorderEnabled(bool enabled)
{
    settings->SetAdaptiveReorderEnabled(enabled);
    emit adaptiveReorderEnabledChanged();
}

bool QmlSettings::udpQosEnabled() const
{
    return settings->GetUdpQosEnabled();
}

void QmlSettings::setUdpQosEnabled(bool enabled)
{
    settings->SetUdpQosEnabled(enabled);
    emit udpQosEnabledChanged();
}

#ifdef CHIAKI_GUI_ENABLE_STEAMDECK_NATIVE
bool QmlSettings::steamDeckHaptics() const
{
    return settings->GetSteamDeckHapticsEnabled();
}

void QmlSettings::setSteamDeckHaptics(bool steamDeckHaptics)
{
    settings->SetSteamDeckHapticsEnabled(steamDeckHaptics);
    emit steamDeckHapticsChanged();
}

bool QmlSettings::verticalDeck() const
{
    return settings->GetVerticalDeckEnabled();
}

void QmlSettings::setVerticalDeck(bool vertical)
{
    settings->SetVerticalDeckEnabled(vertical);
    emit verticalDeckChanged();
}
#endif

bool QmlSettings::fullscreenDoubleClick() const
{
    return settings->GetFullscreenDoubleClickEnabled();
}

void QmlSettings::setFullscreenDoubleClick(bool enabled)
{
    settings->SetFullscreenDoubleClickEnabled(enabled);
    emit fullscreenDoubleClickChanged();
}

bool QmlSettings::buttonsByPosition() const
{
    return settings->GetButtonsByPosition();
}

void QmlSettings::setButtonsByPosition(bool buttonsByPosition)
{
    settings->SetButtonsByPosition(buttonsByPosition);
    emit buttonsByPositionChanged();
}

bool QmlSettings::startMicUnmuted() const
{
    return settings->GetStartMicUnmuted();
}

void QmlSettings::setStartMicUnmuted(bool startMicUnmuted)
{
    settings->SetStartMicUnmuted(startMicUnmuted);
    emit startMicUnmutedChanged();
}

#if CHIAKI_GUI_ENABLE_SPEEX
bool QmlSettings::speechProcessing() const
{
    return settings->GetSpeechProcessingEnabled();
}

void QmlSettings::setSpeechProcessing(bool processing)
{
    settings->SetSpeechProcessingEnabled(processing);
    emit speechProcessingChanged();
}

int QmlSettings::noiseSuppressLevel() const
{
    return settings->GetNoiseSuppressLevel();
}

void QmlSettings::setNoiseSuppressLevel(int level)
{
    settings->SetNoiseSuppressLevel(level);
    emit noiseSuppressLevelChanged();
}

int QmlSettings::echoSuppressLevel() const
{
    return settings->GetEchoSuppressLevel();
}

void QmlSettings::setEchoSuppressLevel(int level)
{
    settings->SetEchoSuppressLevel(level);
    emit echoSuppressLevelChanged();
}
#endif

bool QmlSettings::allowJoystickBackgroundEvents() const
{
    return settings->GetAllowJoystickBackgroundEvents();
}

void QmlSettings::setAllowJoystickBackgroundEvents(bool enabled)
{
    settings->SetAllowJoystickBackgroundEvents(enabled);
    emit allowJoystickBackgroundEventsChanged();
}

int QmlSettings::fpsLocalPS4() const
{
    return settings->GetFPSLocalPS4();
}

void QmlSettings::setFpsLocalPS4(int fps)
{
    settings->SetFPSLocalPS4(static_cast<ChiakiVideoFPSPreset>(fps));
    emit fpsLocalPS4Changed();
}

int QmlSettings::fpsRemotePS4() const
{
    return settings->GetFPSRemotePS4();
}

void QmlSettings::setFpsRemotePS4(int fps)
{
    settings->SetFPSRemotePS4(static_cast<ChiakiVideoFPSPreset>(fps));
    emit fpsRemotePS4Changed();
}

int QmlSettings::fpsLocalPS5() const
{
    return settings->GetFPSLocalPS5();
}

void QmlSettings::setFpsLocalPS5(int fps)
{
    settings->SetFPSLocalPS5(static_cast<ChiakiVideoFPSPreset>(fps));
    emit fpsLocalPS5Changed();
    emit qualityPresetStateChanged();
}

int QmlSettings::fpsRemotePS5() const
{
    return settings->GetFPSRemotePS5();
}

void QmlSettings::setFpsRemotePS5(int fps)
{
    settings->SetFPSRemotePS5(static_cast<ChiakiVideoFPSPreset>(fps));
    emit fpsRemotePS5Changed();
    emit qualityPresetStateChanged();
}

int QmlSettings::bitrateLocalPS4() const
{
    return settings->GetBitrateLocalPS4();
}

void QmlSettings::setBitrateLocalPS4(int bitrate)
{
    settings->SetBitrateLocalPS4(bitrate);
    emit bitrateLocalPS4Changed();
}

int QmlSettings::bitrateRemotePS4() const
{
    return settings->GetBitrateRemotePS4();
}

void QmlSettings::setBitrateRemotePS4(int bitrate)
{
    settings->SetBitrateRemotePS4(bitrate);
    emit bitrateRemotePS4Changed();
}

int QmlSettings::bitrateLocalPS5() const
{
    return settings->GetBitrateLocalPS5();
}

void QmlSettings::setBitrateLocalPS5(int bitrate)
{
    settings->SetBitrateLocalPS5(bitrate);
    emit bitrateLocalPS5Changed();
    emit qualityPresetStateChanged();
}

int QmlSettings::bitrateRemotePS5() const
{
    return settings->GetBitrateRemotePS5();
}

void QmlSettings::setBitrateRemotePS5(int bitrate)
{
    settings->SetBitrateRemotePS5(bitrate);
    emit bitrateRemotePS5Changed();
    emit qualityPresetStateChanged();
}

int QmlSettings::codecLocalPS5() const
{
    return settings->GetCodecLocalPS5();
}

void QmlSettings::setCodecLocalPS5(int codec)
{
    settings->SetCodecLocalPS5(static_cast<ChiakiCodec>(codec));
    emit codecLocalPS5Changed();
    emit qualityPresetStateChanged();
}

int QmlSettings::codecRemotePS5() const
{
    return settings->GetCodecRemotePS5();
}

void QmlSettings::setCodecRemotePS5(int codec)
{
    settings->SetCodecRemotePS5(static_cast<ChiakiCodec>(codec));
    emit codecRemotePS5Changed();
    emit qualityPresetStateChanged();
}

static QString ps5ProfileSummary(ChiakiVideoResolutionPreset resolution,
                                 ChiakiVideoFPSPreset fps,
                                 unsigned int bitrate,
                                 ChiakiCodec codec)
{
    int resolution_height = 0;
    int fallback_bitrate_kbps = 0;
    switch (resolution) {
    case CHIAKI_VIDEO_RESOLUTION_PRESET_360p:
        resolution_height = 360;
        fallback_bitrate_kbps = 2;
        break;
    case CHIAKI_VIDEO_RESOLUTION_PRESET_540p:
        resolution_height = 540;
        fallback_bitrate_kbps = 6;
        break;
    case CHIAKI_VIDEO_RESOLUTION_PRESET_720p:
        resolution_height = 720;
        fallback_bitrate_kbps = 10;
        break;
    case CHIAKI_VIDEO_RESOLUTION_PRESET_1080p:
        resolution_height = 1080;
        fallback_bitrate_kbps = 15;
        break;
    }

    const int fps_value = fps == CHIAKI_VIDEO_FPS_PRESET_30 ? 30 : 60;
    const int bitrate_kbps = bitrate > 0 ? qRound(bitrate / 1000.0) : fallback_bitrate_kbps;
    QString codec_label;
    switch (codec) {
    case CHIAKI_CODEC_H264:
        codec_label = QStringLiteral("H.264");
        break;
    case CHIAKI_CODEC_H265:
        codec_label = QStringLiteral("H.265");
        break;
    case CHIAKI_CODEC_H265_HDR:
        codec_label = QStringLiteral("H.265 HDR");
        break;
    default:
        codec_label = QStringLiteral("Unknown");
        break;
    }
    return QCoreApplication::translate("QmlSettings", "%1p%2 · %3 Mbps · %4")
        .arg(resolution_height)
        .arg(fps_value)
        .arg(bitrate_kbps)
        .arg(codec_label);
}

QString QmlSettings::localPS5ProfileSummary() const
{
    if (!settings)
        return {};
    return ps5ProfileSummary(settings->GetResolutionLocalPS5(),
                             settings->GetFPSLocalPS5(),
                             settings->GetBitrateLocalPS5(),
                             settings->GetCodecLocalPS5());
}

QString QmlSettings::remotePS5ProfileSummary() const
{
    if (!settings)
        return {};
    return ps5ProfileSummary(settings->GetResolutionRemotePS5(),
                             settings->GetFPSRemotePS5(),
                             settings->GetBitrateRemotePS5(),
                             settings->GetCodecRemotePS5());
}

bool QmlSettings::homePresetActive() const
{
    return settings &&
        settings->GetResolutionLocalPS5() == CHIAKI_VIDEO_RESOLUTION_PRESET_1080p &&
        settings->GetFPSLocalPS5() == CHIAKI_VIDEO_FPS_PRESET_60 &&
        settings->GetBitrateLocalPS5() == 100000u &&
        settings->GetCodecLocalPS5() == CHIAKI_CODEC_H265;
}

bool QmlSettings::remoteBalancedPresetActive() const
{
    return settings &&
        settings->GetResolutionRemotePS5() == CHIAKI_VIDEO_RESOLUTION_PRESET_1080p &&
        settings->GetFPSRemotePS5() == CHIAKI_VIDEO_FPS_PRESET_60 &&
        settings->GetBitrateRemotePS5() == 20000u &&
        settings->GetCodecRemotePS5() == CHIAKI_CODEC_H265;
}

bool QmlSettings::highRemotePresetActive() const
{
    return settings &&
        settings->GetResolutionRemotePS5() == CHIAKI_VIDEO_RESOLUTION_PRESET_1080p &&
        settings->GetFPSRemotePS5() == CHIAKI_VIDEO_FPS_PRESET_60 &&
        settings->GetBitrateRemotePS5() == 50000u &&
        settings->GetCodecRemotePS5() == CHIAKI_CODEC_H265;
}

bool QmlSettings::busyWifiPresetActive() const
{
    return settings &&
        settings->GetResolutionRemotePS5() == CHIAKI_VIDEO_RESOLUTION_PRESET_720p &&
        settings->GetFPSRemotePS5() == CHIAKI_VIDEO_FPS_PRESET_60 &&
        settings->GetBitrateRemotePS5() == 12000u &&
        settings->GetCodecRemotePS5() == CHIAKI_CODEC_H265;
}

void QmlSettings::refreshQualityPresetState()
{
    emit qualityPresetStateChanged();
}

int QmlSettings::displayTargetContrast() const
{
    return settings->GetDisplayTargetContrast();
}
void QmlSettings::setDisplayTargetContrast(int contrast)
{
    settings->SetDisplayTargetContrast(contrast);
    emit displayTargetContrastChanged();
}

int QmlSettings::displayTargetPeak() const
{
    return settings->GetDisplayTargetPeak();
}

void QmlSettings::setDisplayTargetPeak(int peak)
{
    settings->SetDisplayTargetPeak(peak);
    emit displayTargetPeakChanged();
}

int QmlSettings::displayTargetPrim() const
{
    return settings->GetDisplayTargetPrim();
}

void QmlSettings::setDisplayTargetPrim(int prim)
{
    settings->SetDisplayTargetPrim(prim);
    emit displayTargetPrimChanged();
}

int QmlSettings::displayTargetTrc() const
{
    return settings->GetDisplayTargetTrc();
}

void QmlSettings::setDisplayTargetTrc(int trc)
{
    settings->SetDisplayTargetTrc(trc);
    emit displayTargetTrcChanged();
}

int QmlSettings::audioBufferSize() const
{
    return settings->GetAudioBufferSizeRaw();
}

void QmlSettings::setAudioBufferSize(int size)
{
    settings->SetAudioBufferSize(size);
    emit audioBufferSizeChanged();
}

int QmlSettings::audioVolume() const
{
    return settings->GetAudioVolume();
}

void QmlSettings::setAudioVolume(int volume)
{
    settings->SetAudioVolume(volume);
    emit audioVolumeChanged();
}

int QmlSettings::micVolume() const
{
    return settings->GetMicVolume();
}

void QmlSettings::setMicVolume(int volume)
{
    settings->SetMicVolume(volume);
    emit micVolumeChanged();
}

QString QmlSettings::audioInDevice() const
{
    return settings->GetAudioInDevice();
}

void QmlSettings::setAudioInDevice(const QString &device)
{
    settings->SetAudioInDevice(device);
    emit audioInDeviceChanged();
}

QString QmlSettings::audioOutDevice() const
{
    return settings->GetAudioOutDevice();
}

void QmlSettings::setAudioOutDevice(const QString &device)
{
    settings->SetAudioOutDevice(device);
    emit audioOutDeviceChanged();
}

QString QmlSettings::decoder() const
{
    return settings->GetHardwareDecoder();
}

void QmlSettings::setDecoder(const QString &decoder)
{
    settings->SetHardwareDecoder(decoder);
    emit decoderChanged();
}

bool QmlSettings::useZeroCopy() const
{
    return settings->GetUseZeroCopy();
}

void QmlSettings::setUseZeroCopy(bool enabled)
{
    settings->SetUseZeroCopy(enabled);
    emit useZeroCopyChanged();
}

bool QmlSettings::vulkanDeferredSwap() const
{
    return settings->GetVulkanDeferredSwap();
}

void QmlSettings::setVulkanDeferredSwap(bool enabled)
{
    settings->SetVulkanDeferredSwap(enabled);
    emit vulkanDeferredSwapChanged();
}

int QmlSettings::windowType() const
{
    return static_cast<int>(settings->GetWindowType());
}

void QmlSettings::setWindowType(int type)
{
    settings->SetWindowType(static_cast<WindowType>(type));
    emit windowTypeChanged();
}

uint QmlSettings::customResolutionWidth() const
{
    return settings->GetCustomResolutionWidth();
}

void QmlSettings::setCustomResolutionWidth(uint width)
{
    settings->SetCustomResolutionWidth(width);
    emit customResolutionWidthChanged();
}

uint QmlSettings::customResolutionHeight() const
{
    return settings->GetCustomResolutionHeight();
}

void QmlSettings::setCustomResolutionHeight(uint length)
{
    settings->SetCustomResolutionHeight(length);
    emit customResolutionHeightChanged();
}

float QmlSettings::sZoomFactor() const
{
    return settings->GetZoomFactor();
}

void QmlSettings::setSZoomFactor(float factor)
{
    settings->SetZoomFactor(factor);
    emit sZoomFactorChanged();
}

int QmlSettings::packetLossReportedMax() const
{
    return static_cast<int>(settings->GetPacketLossReportedMax() * 100);
}

void QmlSettings::setPacketLossReportedMax(int packet_loss_reported_max)
{
    float packet_loss = static_cast<float>(packet_loss_reported_max) / 100.0f;
    settings->SetPacketLossReportedMax(packet_loss);
    emit packetLossReportedMaxChanged();
}

int QmlSettings::videoPreset() const
{
    return static_cast<int>(settings->GetPlaceboPreset());
}

void QmlSettings::setVideoPreset(int preset)
{
    settings->SetPlaceboPreset(static_cast<PlaceboPreset>(preset));
    emit videoPresetChanged();
}

int QmlSettings::rendererBackend() const
{
    return static_cast<int>(settings->GetRenderBackend());
}

void QmlSettings::setRendererBackend(int backend)
{
    if (backend < static_cast<int>(RenderBackend::Vulkan) ||
        backend > static_cast<int>(RenderBackend::OpenGL)) {
        qWarning() << "Ignoring invalid renderer backend value:" << backend;
        return;
    }

    auto next_backend = static_cast<RenderBackend>(backend);
    if (settings->GetRenderBackend() == next_backend)
        return;

    settings->SetRenderBackend(next_backend);
    emit rendererBackendChanged();
    emit qualityPresetStateChanged();
}

bool QmlSettings::restartApplication()
{
    settings->Sync();
    const QString application = QCoreApplication::applicationFilePath();
    const QStringList arguments = QCoreApplication::arguments().mid(1);
    if (!QProcess::startDetached(application, arguments)) {
        qWarning() << "Failed to relaunch application";
        return false;
    }
    return true;
}

QString QmlSettings::autoConnectMac() const
{
    return settings->GetAutoConnectHost().GetServerMAC().ToString();
}

void QmlSettings::setAutoConnectMac(const QString &mac)
{
    settings->SetAutoConnectHost(QByteArray::fromHex(mac.toUtf8()));
    emit autoConnectMacChanged();
}

uint QmlSettings::wifiDroppedNotif() const
{
    return settings->GetWifiDroppedNotif();
}

void QmlSettings::setWifiDroppedNotif(const uint percent)
{
    settings->SetWifiDroppedNotif(percent);
    emit wifiDroppedNotifChanged();
}

bool QmlSettings::skipUpnp() const
{
    return settings->GetSkipUpnp();
}

void QmlSettings::setSkipUpnp(bool skip)
{
    settings->SetSkipUpnp(skip);
    emit skipUpnpChanged();
}

bool QmlSettings::portGuessingEnabled() const
{
    return settings->GetPortGuessingEnabled();
}

void QmlSettings::setPortGuessingEnabled(bool enabled)
{
    settings->SetPortGuessingEnabled(enabled);
    emit portGuessingEnabledChanged();
}

int QmlSettings::portGuessCount() const
{
    return settings->GetPortGuessCount();
}

void QmlSettings::setPortGuessCount(int count)
{
    settings->SetPortGuessCount(count);
    emit portGuessCountChanged();
}

int QmlSettings::portGuessSocketCount() const
{
    return settings->GetPortGuessSocketCount();
}

void QmlSettings::setPortGuessSocketCount(int count)
{
    settings->SetPortGuessSocketCount(count);
    emit portGuessSocketCountChanged();
}

QString QmlSettings::psnAuthToken() const
{
    return settings->GetPsnAuthToken();
}

void QmlSettings::setPsnAuthToken(const QString &auth_token)
{
    settings->SetPsnAuthToken(auth_token);
    emit psnAuthTokenChanged();
}

QString QmlSettings::psnRefreshToken() const
{
    return settings->GetPsnRefreshToken();
}

void QmlSettings::setPsnRefreshToken(const QString &refresh_token)
{
    settings->SetPsnRefreshToken(refresh_token);
    emit psnRefreshTokenChanged();
}

QString QmlSettings::psnAuthTokenExpiry() const
{
    return settings->GetPsnAuthTokenExpiry();
}

void QmlSettings::setPsnAuthTokenExpiry(const QString &expiry)
{
    settings->SetPsnAuthTokenExpiry(expiry);
    emit psnAuthTokenExpiryChanged();
}

QString QmlSettings::psnAccountId() const
{
    return settings->GetPsnAccountId();
}

void QmlSettings::setPsnAccountId(const QString &account_id)
{
    settings->SetPsnAccountId(account_id);
    emit psnAccountIdChanged();
}

bool QmlSettings::mouseTouchEnabled() const
{
    return settings->GetMouseTouchEnabled();
}

void QmlSettings::setMouseTouchEnabled(bool enabled)
{
    settings->SetMouseTouchEnabled(enabled);
    emit mouseTouchEnabledChanged();
}

bool QmlSettings::mouseToStickEnabled() const
{
    return settings->GetMouseToStickEnabled();
}

void QmlSettings::setMouseToStickEnabled(bool enabled)
{
    settings->SetMouseToStickEnabled(enabled);
    emit mouseToStickEnabledChanged();
}

float QmlSettings::mouseToStickSensitivity() const
{
    return settings->GetMouseToStickSensitivity();
}

void QmlSettings::setMouseToStickSensitivity(float sensitivity)
{
    settings->SetMouseToStickSensitivity(sensitivity);
    emit mouseToStickSensitivityChanged();
}

float QmlSettings::mouseToStickDeadzone() const
{
    return settings->GetMouseToStickDeadzone();
}

void QmlSettings::setMouseToStickDeadzone(float deadzone)
{
    settings->SetMouseToStickDeadzone(deadzone);
    emit mouseToStickDeadzoneChanged();
}

float QmlSettings::mouseToStickSmoothing() const
{
    return settings->GetMouseToStickSmoothing();
}

void QmlSettings::setMouseToStickSmoothing(float smoothing)
{
    settings->SetMouseToStickSmoothing(smoothing);
    emit mouseToStickSmoothingChanged();
}

float QmlSettings::mouseToStickYScale() const
{
    return settings->GetMouseToStickYScale();
}

void QmlSettings::setMouseToStickYScale(float scale)
{
    settings->SetMouseToStickYScale(scale);
    emit mouseToStickYScaleChanged();
}

float QmlSettings::mouseToStickAdsScale() const
{
    return settings->GetMouseToStickAdsScale();
}

void QmlSettings::setMouseToStickAdsScale(float scale)
{
    settings->SetMouseToStickAdsScale(scale);
    emit mouseToStickAdsScaleChanged();
}

float QmlSettings::mouseToStickCurve() const
{
    return settings->GetMouseToStickCurve();
}

void QmlSettings::setMouseToStickCurve(float curve)
{
    settings->SetMouseToStickCurve(curve);
    emit mouseToStickCurveChanged();
}

bool QmlSettings::mouseToStickInvertY() const
{
    return settings->GetMouseToStickInvertY();
}

void QmlSettings::setMouseToStickInvertY(bool invert)
{
    settings->SetMouseToStickInvertY(invert);
    emit mouseToStickInvertYChanged();
}

bool QmlSettings::mouseToStickShowDebug() const
{
    return settings->GetMouseToStickShowDebug();
}

void QmlSettings::setMouseToStickShowDebug(bool show)
{
    settings->SetMouseToStickShowDebug(show);
    emit mouseToStickShowDebugChanged();
}

int QmlSettings::mouseToStickForwardAction() const
{
    return static_cast<int>(settings->GetMouseToStickForwardAction());
}

void QmlSettings::setMouseToStickForwardAction(int action)
{
    settings->SetMouseToStickForwardAction(static_cast<MouseSideButtonAction>(action));
    emit mouseToStickForwardActionChanged();
}

int QmlSettings::mouseToStickBackAction() const
{
    return static_cast<int>(settings->GetMouseToStickBackAction());
}

void QmlSettings::setMouseToStickBackAction(int action)
{
    settings->SetMouseToStickBackAction(static_cast<MouseSideButtonAction>(action));
    emit mouseToStickBackActionChanged();
}

bool QmlSettings::keyboardEnabled() const
{
    return settings->GetKeyboardEnabled();
}

void QmlSettings::setKeyboardEnabled(bool enabled)
{
    settings->SetKeyboardEnabled(enabled);
    emit keyboardEnabledChanged();
}

bool QmlSettings::dpadTouchEnabled() const
{
    return settings->GetDpadTouchEnabled();
}

void QmlSettings::setDpadTouchEnabled(bool enabled)
{
    settings->SetDpadTouchEnabled(enabled);
    emit dpadTouchEnabledChanged();
}

uint16_t QmlSettings::dpadTouchIncrement() const
{
    return settings->GetDpadTouchIncrement();
}

void QmlSettings::setDpadTouchIncrement(uint16_t increment)
{
    settings->SetDpadTouchIncrement(increment);
    emit dpadTouchIncrementChanged();
}

uint QmlSettings::dpadTouchShortcut1() const {
	return settings->GetDpadTouchShortcut1();
}
void QmlSettings::setDpadTouchShortcut1(uint button) {
	settings->SetDpadTouchShortcut1(button);
    emit dpadTouchShortcut1Changed();
}

uint QmlSettings::dpadTouchShortcut2() const {
	return settings->GetDpadTouchShortcut2();
}
void QmlSettings::setDpadTouchShortcut2(uint button) {
	settings->SetDpadTouchShortcut2(button);
    emit dpadTouchShortcut2Changed();
}

uint QmlSettings::dpadTouchShortcut3() const {
	return settings->GetDpadTouchShortcut3();
}
void QmlSettings::setDpadTouchShortcut3(uint button) {
	settings->SetDpadTouchShortcut3(button);
    emit dpadTouchShortcut3Changed();
}

uint QmlSettings::dpadTouchShortcut4() const {
	return settings->GetDpadTouchShortcut4();
}
void QmlSettings::setDpadTouchShortcut4(uint button) {
	settings->SetDpadTouchShortcut4(button);
    emit dpadTouchShortcut4Changed();
}

bool QmlSettings::streamMenuEnabled() const
{
    return settings->GetStreamMenuEnabled();
}

void QmlSettings::setStreamMenuEnabled(bool enabled)
{
    settings->SetStreamMenuEnabled(enabled);
    emit streamMenuEnabledChanged();
}

uint QmlSettings::streamMenuShortcut1() const {
	return settings->GetStreamMenuShortcut1();
}
void QmlSettings::setStreamMenuShortcut1(uint button) {
	settings->SetStreamMenuShortcut1(button);
    emit streamMenuShortcut1Changed();
}

uint QmlSettings::streamMenuShortcut2() const {
	return settings->GetStreamMenuShortcut2();
}
void QmlSettings::setStreamMenuShortcut2(uint button) {
	settings->SetStreamMenuShortcut2(button);
    emit streamMenuShortcut2Changed();
}

uint QmlSettings::streamMenuShortcut3() const {
	return settings->GetStreamMenuShortcut3();
}
void QmlSettings::setStreamMenuShortcut3(uint button) {
	settings->SetStreamMenuShortcut3(button);
    emit streamMenuShortcut3Changed();
}

uint QmlSettings::streamMenuShortcut4() const {
	return settings->GetStreamMenuShortcut4();
}
void QmlSettings::setStreamMenuShortcut4(uint button) {
	settings->SetStreamMenuShortcut4(button);
    emit streamMenuShortcut4Changed();
}

bool QmlSettings::cropShortcutEnabled() const
{
    return settings->GetCropShortcutEnabled();
}

void QmlSettings::setCropShortcutEnabled(bool enabled)
{
    settings->SetCropShortcutEnabled(enabled);
    emit cropShortcutEnabledChanged();
}

uint QmlSettings::cropShortcut1() const {
	return settings->GetCropShortcut1();
}
void QmlSettings::setCropShortcut1(uint button) {
	settings->SetCropShortcut1(button);
    emit cropShortcut1Changed();
}

uint QmlSettings::cropShortcut2() const {
	return settings->GetCropShortcut2();
}
void QmlSettings::setCropShortcut2(uint button) {
	settings->SetCropShortcut2(button);
    emit cropShortcut2Changed();
}

uint QmlSettings::cropShortcut3() const {
	return settings->GetCropShortcut3();
}
void QmlSettings::setCropShortcut3(uint button) {
	settings->SetCropShortcut3(button);
    emit cropShortcut3Changed();
}

uint QmlSettings::cropShortcut4() const {
	return settings->GetCropShortcut4();
}
void QmlSettings::setCropShortcut4(uint button) {
	settings->SetCropShortcut4(button);
    emit cropShortcut4Changed();
}

QString QmlSettings::currentProfile() const
{
    return settings->GetCurrentProfile();
}

void QmlSettings::setCurrentProfile(const QString &profile)
{
    settings->SetCurrentProfile(profile);
    emit currentProfileChanged();
}

int QmlSettings::placeboUpscaler() const
{
    return static_cast<int>(settings->GetPlaceboUpscaler());
}
void QmlSettings::setPlaceboUpscaler(int upscaler)
{
    settings->SetPlaceboUpscaler(static_cast<PlaceboUpscaler>(upscaler));
    emit placeboUpscalerChanged();
    emit placeboChanged();
}

int QmlSettings::placeboPlaneUpscaler() const
{
    return static_cast<int>(settings->GetPlaceboPlaneUpscaler());
}
void QmlSettings::setPlaceboPlaneUpscaler(int upscaler)
{
    settings->SetPlaceboPlaneUpscaler(static_cast<PlaceboUpscaler>(upscaler));
    emit placeboPlaneUpscalerChanged();
    emit placeboChanged();
}

int QmlSettings::placeboDownscaler() const
{
    return static_cast<int>(settings->GetPlaceboDownscaler());
}
void QmlSettings::setPlaceboDownscaler(int downscaler)
{
    settings->SetPlaceboDownscaler(static_cast<PlaceboDownscaler>(downscaler));
    emit placeboDownscalerChanged();
    emit placeboChanged();
}

int QmlSettings::placeboPlaneDownscaler() const
{
    return static_cast<int>(settings->GetPlaceboPlaneDownscaler());
}
void QmlSettings::setPlaceboPlaneDownscaler(int downscaler)
{
    settings->SetPlaceboPlaneDownscaler(static_cast<PlaceboDownscaler>(downscaler));
    emit placeboPlaneDownscalerChanged();
    emit placeboChanged();
}

int QmlSettings::placeboFrameMixer() const
{
    return static_cast<int>(settings->GetPlaceboFrameMixer());
}
bool QmlSettings::directFrameMapping() const
{
    return settings->GetDirectFrameMapping();
}

void QmlSettings::setDirectFrameMapping(bool enabled)
{
    if (enabled == settings->GetDirectFrameMapping())
        return;
    settings->SetDirectFrameMapping(enabled);
    emit directFrameMappingChanged();
}

void QmlSettings::setPlaceboFrameMixer(int mixer)
{
    settings->SetPlaceboFrameMixer(static_cast<PlaceboFrameMixer>(mixer));
    emit placeboFrameMixerChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboDeinterlaceEnabled() const
{
    return settings->GetPlaceboDeinterlaceEnabled();
}

void QmlSettings::setPlaceboDeinterlaceEnabled(bool enabled)
{
    settings->SetPlaceboDeinterlaceEnabled(enabled);
    emit placeboDeinterlaceEnabledChanged();
    emit placeboChanged();
}

int QmlSettings::placeboDeinterlacePreset() const
{
    return static_cast<int>(settings->GetPlaceboDeinterlacePreset());
}

void QmlSettings::setPlaceboDeinterlacePreset(int preset)
{
    settings->SetPlaceboDeinterlacePreset(static_cast<PlaceboDeinterlacePreset>(preset));
    emit placeboDeinterlacePresetChanged();
    emit placeboChanged();
}

int QmlSettings::placeboDeinterlaceAlgorithm() const
{
    return static_cast<int>(settings->GetPlaceboDeinterlaceAlgorithm());
}

void QmlSettings::setPlaceboDeinterlaceAlgorithm(int algorithm)
{
    settings->SetPlaceboDeinterlaceAlgorithm(static_cast<PlaceboDeinterlaceAlgorithm>(algorithm));
    emit placeboDeinterlaceAlgorithmChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboDeinterlaceSkipSpatial() const
{
    return settings->GetPlaceboDeinterlaceSkipSpatial();
}

void QmlSettings::setPlaceboDeinterlaceSkipSpatial(bool skip)
{
    settings->SetPlaceboDeinterlaceSkipSpatial(skip);
    emit placeboDeinterlaceSkipSpatialChanged();
    emit placeboChanged();
}

float QmlSettings::placeboAntiringingStrength() const
{
    return settings->GetPlaceboAntiringingStrength();
}
void QmlSettings::setPlaceboAntiringingStrength(float strength)
{
    settings->SetPlaceboAntiringingStrength(strength);
    emit placeboAntiringingStrengthChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboDebandEnabled() const
{
    return settings->GetPlaceboDebandEnabled();
}
void QmlSettings::setPlaceboDebandEnabled(bool enabled)
{
    settings->SetPlaceboDebandEnabled(enabled);
    emit placeboDebandEnabledChanged();
    emit placeboChanged();
}

int QmlSettings::placeboDebandPreset() const
{
    return static_cast<int>(settings->GetPlaceboDebandPreset());
}
void QmlSettings::setPlaceboDebandPreset(int preset)
{
    settings->SetPlaceboDebandPreset(static_cast<PlaceboDebandPreset>(preset));
    emit placeboDebandPresetChanged();
    emit placeboChanged();
}

int QmlSettings::placeboDebandIterations() const
{
    return settings->GetPlaceboDebandIterations();
}
void QmlSettings::setPlaceboDebandIterations(int iterations)
{
    settings->SetPlaceboDebandIterations(iterations);
    emit placeboDebandIterationsChanged();
    emit placeboChanged();
}

float QmlSettings::placeboDebandThreshold() const
{
    return settings->GetPlaceboDebandThreshold();
}
void QmlSettings::setPlaceboDebandThreshold(float threshold)
{
    settings->SetPlaceboDebandThreshold(threshold);
    emit placeboDebandThresholdChanged();
    emit placeboChanged();
}

float QmlSettings::placeboDebandRadius() const
{
    return settings->GetPlaceboDebandRadius();
}
void QmlSettings::setPlaceboDebandRadius(float radius)
{
    settings->SetPlaceboDebandRadius(radius);
    emit placeboDebandRadiusChanged();
    emit placeboChanged();
}

float QmlSettings::placeboDebandGrain() const
{
    return settings->GetPlaceboDebandGrain();
}
void QmlSettings::setPlaceboDebandGrain(float grain)
{
    settings->SetPlaceboDebandGrain(grain);
    emit placeboDebandGrainChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboSigmoidEnabled() const
{
    return settings->GetPlaceboSigmoidEnabled();
}
void QmlSettings::setPlaceboSigmoidEnabled(bool enabled)
{
    settings->SetPlaceboSigmoidEnabled(enabled);
    emit placeboSigmoidEnabledChanged();
    emit placeboChanged();
}

int QmlSettings::placeboSigmoidPreset() const
{
    return static_cast<int>(settings->GetPlaceboSigmoidPreset());
}
void QmlSettings::setPlaceboSigmoidPreset(int preset)
{
    settings->SetPlaceboSigmoidPreset(static_cast<PlaceboSigmoidPreset>(preset));
    emit placeboSigmoidPresetChanged();
    emit placeboChanged();
}

float QmlSettings::placeboSigmoidCenter() const
{
    return settings->GetPlaceboSigmoidCenter();
}
void QmlSettings::setPlaceboSigmoidCenter(float center)
{
    settings->SetPlaceboSigmoidCenter(center);
    emit placeboSigmoidCenterChanged();
    emit placeboChanged();
}

float QmlSettings::placeboSigmoidSlope() const
{
    return settings->GetPlaceboSigmoidSlope();
}
void QmlSettings::setPlaceboSigmoidSlope(float slope)
{
    settings->SetPlaceboSigmoidSlope(slope);
    emit placeboSigmoidSlopeChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboColorAdjustmentEnabled() const
{
    return settings->GetPlaceboColorAdjustmentEnabled();
}
void QmlSettings::setPlaceboColorAdjustmentEnabled(bool enabled)
{
    settings->SetPlaceboColorAdjustmentEnabled(enabled);
    emit placeboColorAdjustmentEnabledChanged();
    emit placeboChanged();
}

int QmlSettings::placeboColorAdjustmentPreset() const
{
    return static_cast<int>(settings->GetPlaceboColorAdjustmentPreset());
}
void QmlSettings::setPlaceboColorAdjustmentPreset(int preset)
{
    settings->SetPlaceboColorAdjustmentPreset(static_cast<PlaceboColorAdjustmentPreset>(preset));
    emit placeboColorAdjustmentPresetChanged();
    emit placeboChanged();
}

float QmlSettings::placeboColorAdjustmentBrightness() const
{
    return settings->GetPlaceboColorAdjustmentBrightness();
}
void QmlSettings::setPlaceboColorAdjustmentBrightness(float brightness)
{
    settings->SetPlaceboColorAdjustmentBrightness(brightness);
    emit placeboColorAdjustmentBrightnessChanged();
    emit placeboChanged();
}

float QmlSettings::placeboColorAdjustmentContrast() const
{
    return settings->GetPlaceboColorAdjustmentContrast();
}
void QmlSettings::setPlaceboColorAdjustmentContrast(float contrast)
{
    settings->SetPlaceboColorAdjustmentContrast(contrast);
    emit placeboColorAdjustmentContrastChanged();
    emit placeboChanged();
}

float QmlSettings::placeboColorAdjustmentSaturation() const
{
    return settings->GetPlaceboColorAdjustmentSaturation();
}
void QmlSettings::setPlaceboColorAdjustmentSaturation(float saturation)
{
    settings->SetPlaceboColorAdjustmentSaturation(saturation);
    emit placeboColorAdjustmentSaturationChanged();
    emit placeboChanged();
}

float QmlSettings::placeboColorAdjustmentHue() const
{
    return settings->GetPlaceboColorAdjustmentHue();
}
void QmlSettings::setPlaceboColorAdjustmentHue(float hue)
{
    settings->SetPlaceboColorAdjustmentHue(hue);
    emit placeboColorAdjustmentHueChanged();
    emit placeboChanged();
}

float QmlSettings::placeboColorAdjustmentGamma() const
{
    return settings->GetPlaceboColorAdjustmentGamma();
}
void QmlSettings::setPlaceboColorAdjustmentGamma(float gamma)
{
    settings->SetPlaceboColorAdjustmentGamma(gamma);
    emit placeboColorAdjustmentGammaChanged();
    emit placeboChanged();
}

float QmlSettings::placeboColorAdjustmentTemperature() const
{
    return settings->GetPlaceboColorAdjustmentTemperature();
}
void QmlSettings::setPlaceboColorAdjustmentTemperature(float temperature)
{
    settings->SetPlaceboColorAdjustmentTemperature(temperature);
    emit placeboColorAdjustmentTemperatureChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboPeakDetectionEnabled() const
{
    return settings->GetPlaceboPeakDetectionEnabled();
}
void QmlSettings::setPlaceboPeakDetectionEnabled(bool enabled)
{
    settings->SetPlaceboPeakDetectionEnabled(enabled);
    emit placeboPeakDetectionEnabledChanged();
    emit placeboChanged();
}

int QmlSettings::placeboPeakDetectionPreset() const
{
    return static_cast<int>(settings->GetPlaceboPeakDetectionPreset());
}
void QmlSettings::setPlaceboPeakDetectionPreset(int preset)
{
    settings->SetPlaceboPeakDetectionPreset(static_cast<PlaceboPeakDetectionPreset>(preset));
    emit placeboPeakDetectionPresetChanged();
    emit placeboChanged();
}

float QmlSettings::placeboPeakDetectionPeakSmoothingPeriod() const
{
    return settings->GetPlaceboPeakDetectionPeakSmoothingPeriod();
}
void QmlSettings::setPlaceboPeakDetectionPeakSmoothingPeriod(float period)
{
    settings->SetPlaceboPeakDetectionPeakSmoothingPeriod(period);
    emit placeboPeakDetectionPeakSmoothingPeriodChanged();
    emit placeboChanged();
}

float QmlSettings::placeboPeakDetectionSceneThresholdLow() const
{
    return settings->GetPlaceboPeakDetectionSceneThresholdLow();
}
void QmlSettings::setPlaceboPeakDetectionSceneThresholdLow(float threshold_low)
{
    settings->SetPlaceboPeakDetectionSceneThresholdLow(threshold_low);
    emit placeboPeakDetectionSceneThresholdLowChanged();
    emit placeboChanged();
}

float QmlSettings::placeboPeakDetectionSceneThresholdHigh() const
{
    return settings->GetPlaceboPeakDetectionSceneThresholdHigh();
}
void QmlSettings::setPlaceboPeakDetectionSceneThresholdHigh(float threshold_high)
{
    settings->SetPlaceboPeakDetectionSceneThresholdHigh(threshold_high);
    emit placeboPeakDetectionSceneThresholdHighChanged();
    emit placeboChanged();
}

float QmlSettings::placeboPeakDetectionPeakPercentile() const
{
    return settings->GetPlaceboPeakDetectionPeakPercentile();
}
void QmlSettings::setPlaceboPeakDetectionPeakPercentile(float percentile)
{
    settings->SetPlaceboPeakDetectionPeakPercentile(percentile);
    emit placeboPeakDetectionPeakPercentileChanged();
    emit placeboChanged();
}

float QmlSettings::placeboPeakDetectionBlackCutoff() const
{
    return settings->GetPlaceboPeakDetectionBlackCutoff();
}
void QmlSettings::setPlaceboPeakDetectionBlackCutoff(float cutoff)
{
    settings->SetPlaceboPeakDetectionBlackCutoff(cutoff);
    emit placeboPeakDetectionBlackCutoffChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboPeakDetectionAllowDelayedPeak() const
{
    return settings->GetPlaceboPeakDetectionAllowDelayedPeak();
}
void QmlSettings::setPlaceboPeakDetectionAllowDelayedPeak(bool allowed)
{
    settings->SetPlaceboPeakDetectionAllowDelayedPeak(allowed);
    emit placeboPeakDetectionAllowDelayedPeakChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboColorMappingEnabled() const
{
    return settings->GetPlaceboColorMappingEnabled();
}
void QmlSettings::setPlaceboColorMappingEnabled(bool enabled)
{
    settings->SetPlaceboColorMappingEnabled(enabled);
    emit placeboColorMappingEnabledChanged();
    emit placeboChanged();
}

int QmlSettings::placeboColorMappingPreset() const
{
    return static_cast<int>(settings->GetPlaceboColorMappingPreset());
}
void QmlSettings::setPlaceboColorMappingPreset(int preset)
{
    settings->SetPlaceboColorMappingPreset(static_cast<PlaceboColorMappingPreset>(preset));
    emit placeboColorMappingPresetChanged();
    emit placeboChanged();
}

int QmlSettings::placeboGamutMappingFunction() const
{
    return static_cast<int>(settings->GetPlaceboGamutMappingFunction());
}
void QmlSettings::setPlaceboGamutMappingFunction(int function)
{
    settings->SetPlaceboGamutMappingFunction(static_cast<PlaceboGamutMappingFunction>(function));
    emit placeboGamutMappingFunctionChanged();
    emit placeboChanged();
}

float QmlSettings::placeboGamutMappingPerceptualDeadzone() const
{
    return settings->GetPlaceboGamutMappingPerceptualDeadzone();
}
void QmlSettings::setPlaceboGamutMappingPerceptualDeadzone(float deadzone)
{
    settings->SetPlaceboGamutMappingPerceptualDeadzone(deadzone);
    emit placeboGamutMappingPerceptualDeadzoneChanged();
    emit placeboChanged();
}

float QmlSettings::placeboGamutMappingPerceptualStrength() const
{
    return settings->GetPlaceboGamutMappingPerceptualStrength();
}
void QmlSettings::setPlaceboGamutMappingPerceptualStrength(float strength)
{
    settings->SetPlaceboGamutMappingPerceptualStrength(strength);
    emit placeboGamutMappingPerceptualStrengthChanged();
    emit placeboChanged();
}

float QmlSettings::placeboGamutMappingColorimetricGamma() const
{
    return settings->GetPlaceboGamutMappingColorimetricGamma();
}
void QmlSettings::setPlaceboGamutMappingColorimetricGamma(float gamma)
{
    settings->SetPlaceboGamutMappingColorimetricGamma(gamma);
    emit placeboGamutMappingColorimetricGammaChanged();
    emit placeboChanged();
}

float QmlSettings::placeboGamutMappingSoftClipKnee() const
{
    return settings->GetPlaceboGamutMappingSoftClipKnee();
}
void QmlSettings::setPlaceboGamutMappingSoftClipKnee(float knee)
{
    settings->SetPlaceboGamutMappingSoftClipKnee(knee);
    emit placeboGamutMappingSoftClipKneeChanged();
    emit placeboChanged();
}

float QmlSettings::placeboGamutMappingSoftClipDesat() const
{
    return settings->GetPlaceboGamutMappingSoftClipDesat();
}
void QmlSettings::setPlaceboGamutMappingSoftClipDesat(float desat)
{
    settings->SetPlaceboGamutMappingSoftClipDesat(desat);
    emit placeboGamutMappingSoftClipDesatChanged();
    emit placeboChanged();
}

int QmlSettings::placeboGamutMappingLut3dSizeI() const
{
    return settings->GetPlaceboGamutMappingLut3dSizeI();
}
void QmlSettings::setPlaceboGamutMappingLut3dSizeI(int size)
{
    settings->SetPlaceboGamutMappingLut3dSizeI(size);
    emit placeboGamutMappingLut3dSizeIChanged();
    emit placeboChanged();
}

int QmlSettings::placeboGamutMappingLut3dSizeC() const
{
    return settings->GetPlaceboGamutMappingLut3dSizeC();
}
void QmlSettings::setPlaceboGamutMappingLut3dSizeC(int size)
{
    settings->SetPlaceboGamutMappingLut3dSizeC(size);
    emit placeboGamutMappingLut3dSizeCChanged();
    emit placeboChanged();
}

int QmlSettings::placeboGamutMappingLut3dSizeH() const
{
    return settings->GetPlaceboGamutMappingLut3dSizeH();
}
void QmlSettings::setPlaceboGamutMappingLut3dSizeH(int size)
{
    settings->SetPlaceboGamutMappingLut3dSizeH(size);
    emit placeboGamutMappingLut3dSizeHChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboGamutMappingLut3dTricubicEnabled() const
{
    return settings->GetPlaceboGamutMappingLut3dTricubicEnabled();
}
void QmlSettings::setPlaceboGamutMappingLut3dTricubicEnabled(bool enabled)
{
    settings->SetPlaceboGamutMappingLut3dTricubicEnabled(enabled);
    emit placeboGamutMappingLut3dTricubicEnabledChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboGamutMappingGamutExpansionEnabled() const
{
    return settings->GetPlaceboGamutMappingGamutExpansionEnabled();
}
void QmlSettings::setPlaceboGamutMappingGamutExpansionEnabled(bool enabled)
{
    settings->SetPlaceboGamutMappingGamutExpansionEnabled(enabled);
    emit placeboGamutMappingGamutExpansionEnabledChanged();
    emit placeboChanged();
}

int QmlSettings::placeboToneMappingFunction() const
{
    return static_cast<int>(settings->GetPlaceboToneMappingFunction());
}
void QmlSettings::setPlaceboToneMappingFunction(int function)
{
    settings->SetPlaceboToneMappingFunction(static_cast<PlaceboToneMappingFunction>(function));
    emit placeboToneMappingFunctionChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingKneeAdaptation() const
{
    return settings->GetPlaceboToneMappingKneeAdaptation();
}
void QmlSettings::setPlaceboToneMappingKneeAdaptation(float adaptation)
{
    settings->SetPlaceboToneMappingKneeAdaptation(adaptation);
    emit placeboToneMappingKneeAdaptationChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingKneeMinimum() const
{
    return settings->GetPlaceboToneMappingKneeMinimum();
}
void QmlSettings::setPlaceboToneMappingKneeMinimum(float min)
{
    settings->SetPlaceboToneMappingKneeMinimum(min);
    emit placeboToneMappingKneeMinimumChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingKneeMaximum() const
{
    return settings->GetPlaceboToneMappingKneeMaximum();
}
void QmlSettings::setPlaceboToneMappingKneeMaximum(float max)
{
    settings->SetPlaceboToneMappingKneeMaximum(max);
    emit placeboToneMappingKneeMaximumChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingKneeDefault() const
{
    return settings->GetPlaceboToneMappingKneeDefault();
}
void QmlSettings::setPlaceboToneMappingKneeDefault(float default_knee)
{
    settings->SetPlaceboToneMappingKneeDefault(default_knee);
    emit placeboToneMappingKneeDefaultChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingKneeOffset() const
{
    return settings->GetPlaceboToneMappingKneeOffset();
}
void QmlSettings::setPlaceboToneMappingKneeOffset(float offset)
{
    settings->SetPlaceboToneMappingKneeOffset(offset);
    emit placeboToneMappingKneeOffsetChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingSlopeTuning() const
{
    return settings->GetPlaceboToneMappingSlopeTuning();
}
void QmlSettings::setPlaceboToneMappingSlopeTuning(float tuning)
{
    settings->SetPlaceboToneMappingSlopeTuning(tuning);
    emit placeboToneMappingSlopeTuningChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingSlopeOffset() const
{
    return settings->GetPlaceboToneMappingSlopeOffset();
}
void QmlSettings::setPlaceboToneMappingSlopeOffset(float offset)
{
    settings->SetPlaceboToneMappingSlopeOffset(offset);
    emit placeboToneMappingSlopeOffsetChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingSplineContrast() const
{
    return settings->GetPlaceboToneMappingSplineContrast();
}
void QmlSettings::setPlaceboToneMappingSplineContrast(float contrast)
{
    settings->SetPlaceboToneMappingSplineContrast(contrast);
    emit placeboToneMappingSplineContrastChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingReinhardContrast() const
{
    return settings->GetPlaceboToneMappingReinhardContrast();
}
void QmlSettings::setPlaceboToneMappingReinhardContrast(float contrast)
{
    settings->SetPlaceboToneMappingReinhardContrast(contrast);
    emit placeboToneMappingReinhardContrastChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingLinearKnee() const
{
    return settings->GetPlaceboToneMappingLinearKnee();
}
void QmlSettings::setPlaceboToneMappingLinearKnee(float knee)
{
    settings->SetPlaceboToneMappingLinearKnee(knee);
    emit placeboToneMappingLinearKneeChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingExposure() const
{
    return settings->GetPlaceboToneMappingExposure();
}
void QmlSettings::setPlaceboToneMappingExposure(float exposure)
{
    settings->SetPlaceboToneMappingExposure(exposure);
    emit placeboToneMappingExposureChanged();
    emit placeboChanged();
}

bool QmlSettings::placeboToneMappingInverseToneMappingEnabled() const
{
    return settings->GetPlaceboToneMappingInverseToneMappingEnabled();
}
void QmlSettings::setPlaceboToneMappingInverseToneMappingEnabled(bool enabled)
{
    settings->SetPlaceboToneMappingInverseToneMappingEnabled(enabled);
    emit placeboToneMappingInverseToneMappingEnabledChanged();
    emit placeboChanged();
}

int QmlSettings::placeboToneMappingMetadata() const
{
    return static_cast<int>(settings->GetPlaceboToneMappingMetadata());
}
void QmlSettings::setPlaceboToneMappingMetadata(int metadata)
{
    settings->SetPlaceboToneMappingMetadata(static_cast<PlaceboToneMappingMetadata>(metadata));
    emit placeboToneMappingMetadataChanged();
    emit placeboChanged();
}

int QmlSettings::placeboToneMappingToneLutSize() const
{
    return settings->GetPlaceboToneMappingToneLutSize();
}
void QmlSettings::setPlaceboToneMappingToneLutSize(int size)
{
    settings->SetPlaceboToneMappingToneLutSize(size);
    emit placeboToneMappingToneLutSizeChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingContrastRecovery() const
{
    return settings->GetPlaceboToneMappingContrastRecovery();
}
void QmlSettings::setPlaceboToneMappingContrastRecovery(float recovery)
{
    settings->SetPlaceboToneMappingContrastRecovery(recovery);
    emit placeboToneMappingContrastRecoveryChanged();
    emit placeboChanged();
}

float QmlSettings::placeboToneMappingContrastSmoothness() const
{
    return settings->GetPlaceboToneMappingContrastSmoothness();
}
void QmlSettings::setPlaceboToneMappingContrastSmoothness(float smoothness)
{
    settings->SetPlaceboToneMappingContrastSmoothness(smoothness);
    emit placeboToneMappingContrastSmoothnessChanged();
    emit placeboChanged();
}

QString QmlSettings::logDirectory() const
{
    return GetLogBaseDir();
}

void QmlSettings::clearKeyMapping()
{
    settings->ClearKeyMapping();
    emit controllerMappingChanged();
}

QStringList QmlSettings::availableDecoders() const
{
    static QSet<QString> allowed = {
        "vulkan",
#if defined(Q_OS_LINUX)
        "vaapi",
        "cuda",
#elif defined(Q_OS_MACOS)
        "videotoolbox",
#elif defined(Q_OS_WIN)
        "d3d11va",
        "cuda",
#endif
    };
    QStringList out = {"none"};
    enum AVHWDeviceType hw_dev = AV_HWDEVICE_TYPE_NONE;
    while (true) {
        hw_dev = av_hwdevice_iterate_types(hw_dev);
        if (hw_dev == AV_HWDEVICE_TYPE_NONE)
            break;
        const QString name = QString::fromUtf8(av_hwdevice_get_type_name(hw_dev));
        if (allowed.contains(name) && hwDecoderRuntimeAvailable(name))
            out.append(name);
    }
    out.append("auto");
    return out;
}

QStringList QmlSettings::availableAudioOutDevices() const
{
    return audio_out_devices;
}

QStringList QmlSettings::availableAudioInDevices() const
{
    return audio_in_devices;
}

QVariantList QmlSettings::registeredHosts() const
{
    QVariantList out;
    for (const auto &host : settings->GetRegisteredHosts()) {
        QVariantMap m;
        m["name"] = host.GetServerNickname();
        m["mac"] = host.GetServerMAC().ToString();
        m["ps5"] = chiaki_target_is_ps5(host.GetTarget());
        out.append(m);
    }
    return out;
}

QStringList QmlSettings::profiles() const
{
    QStringList out = settings->GetProfiles();
    out.prepend("default");
    out.append("create new profile");
    return out;
}

void QmlSettings::deleteProfile(QString profile)
{
    if(!profile.isEmpty())
        settings->DeleteProfile(std::move(profile));
}

QVariantList QmlSettings::controllerMapping() const
{
    QVariantList out;
    auto key_map = settings->GetControllerMapping();
    for (auto it = key_map.cbegin(); it != key_map.cend(); ++it) {
        QVariantMap m;
        m["buttonName"] = Settings::GetChiakiControllerButtonName(it.key());
        m["buttonValue"] = it.key();
        m["keyName"] = QKeySequence(it.value()).toString();
        out.append(m);
    }
    return out;
}

QString QmlSettings::stringForDpadShortcut() const
{
    QString shortcut_string = "";
    bool plus_next = false;
    uint shortcut1 = settings->GetDpadTouchShortcut1();
    uint shortcut2 = settings->GetDpadTouchShortcut2();
    uint shortcut3 = settings->GetDpadTouchShortcut3();
    uint shortcut4 = settings->GetDpadTouchShortcut4();
    if(shortcut1)
    {
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut1 - 1)));
        plus_next = true;
    }
    if(shortcut2)
    {
        if(plus_next)
            shortcut_string.append("+");
        plus_next = true;
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut2 - 1)));
    }
    if(shortcut3)
    {
        if(plus_next)
            shortcut_string.append("+");
        plus_next = true;
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut3 - 1)));
    }
    if(shortcut4)
    {
        if(plus_next)
            shortcut_string.append("+");
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut4 - 1)));
    }
    return shortcut_string;
}

QString QmlSettings::stringForStreamMenuShortcut() const
{
    QString shortcut_string = "";
    bool plus_next = false;
    uint shortcut1 = settings->GetStreamMenuShortcut1();
    uint shortcut2 = settings->GetStreamMenuShortcut2();
    uint shortcut3 = settings->GetStreamMenuShortcut3();
    uint shortcut4 = settings->GetStreamMenuShortcut4();
    if(shortcut1)
    {
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut1 - 1)));
        plus_next = true;
    }
    if(shortcut2)
    {
        if(plus_next)
            shortcut_string.append("+");
        plus_next = true;
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut2 - 1)));
    }
    if(shortcut3)
    {
        if(plus_next)
            shortcut_string.append("+");
        plus_next = true;
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut3 - 1)));
    }
    if(shortcut4)
    {
        if(plus_next)
            shortcut_string.append("+");
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut4 - 1)));
    }
    return shortcut_string;
}

QString QmlSettings::stringForCropShortcut() const
{
    QString shortcut_string = "";
    bool plus_next = false;
    const QList<uint> combo = settings->GetCropShortcutCombo();
    for(uint shortcut : combo)
    {
        if(!shortcut)
            continue;
        if(plus_next)
            shortcut_string.append("+");
        plus_next = true;
        shortcut_string.append(Settings::GetChiakiControllerButtonName(1 << (shortcut - 1)));
    }
    return shortcut_string;
}

bool QmlSettings::applyQualityPreset(const QString &preset)
{
    const QString key = preset.trimmed().toLower();
    const bool home = key == QStringLiteral("home");
    const bool remote_balanced = key == QStringLiteral("remote_balanced") ||
        key == QStringLiteral("remote-balanced") || key == QStringLiteral("remote balanced");
    const bool high_remote = key == QStringLiteral("high_remote") ||
        key == QStringLiteral("high-remote") || key == QStringLiteral("high remote");
    const bool busy_wifi = key == QStringLiteral("busy_wifi") ||
        key == QStringLiteral("busy-wifi") || key == QStringLiteral("busy wifi");

    if (!home && !remote_balanced && !high_remote && !busy_wifi)
        return false;

    if (home) {
        // Local profile: resolution first, bitrate last (resolution changes reset the
        // effective bitrate to the preset default in the settings UI).
        settings->SetResolutionLocalPS5(CHIAKI_VIDEO_RESOLUTION_PRESET_1080p);
        emit resolutionLocalPS5Changed();
        settings->SetFPSLocalPS5(CHIAKI_VIDEO_FPS_PRESET_60);
        emit fpsLocalPS5Changed();
        settings->SetCodecLocalPS5(CHIAKI_CODEC_H265);
        emit codecLocalPS5Changed();
        settings->SetBitrateLocalPS5(100000);
        emit bitrateLocalPS5Changed();
    } else {
        // Remote-only presets never overwrite the Local profile.
        ChiakiVideoResolutionPreset resolution = CHIAKI_VIDEO_RESOLUTION_PRESET_720p;
        unsigned int bitrate = 12000;
        if (remote_balanced) {
            resolution = CHIAKI_VIDEO_RESOLUTION_PRESET_1080p;
            bitrate = 20000;
        } else if (high_remote) {
            resolution = CHIAKI_VIDEO_RESOLUTION_PRESET_1080p;
            bitrate = 50000;
        }
        settings->SetResolutionRemotePS5(resolution);
        emit resolutionRemotePS5Changed();
        settings->SetFPSRemotePS5(CHIAKI_VIDEO_FPS_PRESET_60);
        emit fpsRemotePS5Changed();
        settings->SetCodecRemotePS5(CHIAKI_CODEC_H265);
        emit codecRemotePS5Changed();
        settings->SetBitrateRemotePS5(bitrate);
        emit bitrateRemotePS5Changed();
    }
    settings->Sync();
    emit qualityPresetStateChanged();

    const QString message = home
        ? tr("Home (Local) active: 1080p60 · 100 Mbps · H.265")
        : (remote_balanced
               ? tr("Remote Balanced (Remote) active: 1080p60 · 20 Mbps · H.265")
               : (high_remote
                      ? tr("High Remote (Remote) active: 1080p60 · 50 Mbps · H.265")
                      : tr("Busy Wi-Fi (Remote) active: 720p60 · 12 Mbps · H.265")));
    emit qualityPresetApplied(message);
    return true;
}

void QmlSettings::applyMouseToStickBO3Preset()
{
    // Black Ops 3 reference tuning: 1.00x maps 18,000 counts/s to full deflection.
    // These values assume the in-game aim sensitivity is 14/14 for both sticks.
    settings->SetMouseToStickEnabled(true);
    settings->SetMouseToStickSensitivity(1.0f);
    settings->SetMouseToStickDeadzone(0.16f);
    settings->SetMouseToStickSmoothing(0.18f);
    settings->SetMouseToStickYScale(1.0f);
    settings->SetMouseToStickAdsScale(0.85f);
    settings->SetMouseToStickCurve(0.65f);
    settings->SetMouseToStickInvertY(false);
    settings->Sync();
    emit mouseToStickEnabledChanged();
    emit mouseToStickSensitivityChanged();
    emit mouseToStickDeadzoneChanged();
    emit mouseToStickSmoothingChanged();
    emit mouseToStickYScaleChanged();
    emit mouseToStickAdsScaleChanged();
    emit mouseToStickCurveChanged();
    emit mouseToStickInvertYChanged();
}

void QmlSettings::deleteRegisteredHost(int index)
{
    settings->RemoveRegisteredHost(settings->GetRegisteredHosts().value(index).GetServerMAC());
}

void QmlSettings::refreshAudioDevices()
{
    using Result = QPair<QStringList,QStringList>;
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher]() {
        watcher->deleteLater();
        const Result result = watcher->result();
        audio_in_devices = result.first;
        audio_out_devices = result.second;
        emit audioDevicesChanged();
    });
    watcher->setFuture(QtConcurrent::run([]() {
        Result res;
        int count = SDL_GetNumAudioDevices(true);
        for (int i = 0; i < count; i++)
            res.first.append(SDL_GetAudioDeviceName(i, true));
        count = SDL_GetNumAudioDevices(false);
        for (int i = 0; i < count; i++)
            res.second.append(SDL_GetAudioDeviceName(i, false));
        return res;
    }));
}

QString QmlSettings::changeControllerKey(int button, int key)
{
    Qt::Key qt_key = Qt::Key(key);
    settings->SetControllerButtonMapping(button, qt_key);
    emit controllerMappingChanged(); // Refresh the list, otherwise it still holds the old mapping and "Reset All Keys" may not update it
    return QKeySequence(qt_key).toString();
}

void QmlSettings::setSettings(Settings *new_settings)
{
    settings = new_settings;
    connect(settings, &Settings::RegisteredHostsUpdated, this, &QmlSettings::registeredHostsChanged);
    connect(settings, &Settings::ProfilesUpdated, this, &QmlSettings::profilesChanged);
    refreshAllKeys();
}

void QmlSettings::refreshAllKeys()
{
    emit remotePlayAskChanged();
    emit addSteamShortcutAskChanged();
    emit hideCursorChanged();
    emit audioVideoDisabledChanged();
    emit resolutionLocalPS4Changed();
    emit resolutionRemotePS4Changed();
    emit resolutionLocalPS5Changed();
    emit resolutionRemotePS5Changed();
    emit disconnectActionChanged();
    emit suspendActionChanged();
    emit logVerboseChanged();
    emit logSanitizeChanged();
    emit vSyncEnabledChanged();
    emit hapticOverrideChanged();
    emit rumbleHapticsIntensityChanged();
    emit buttonsByPositionChanged();
    emit allowJoystickBackgroundEventsChanged();
    emit startMicUnmutedChanged();
    emit showStreamStatsChanged();
    emit compactStatsEnabledChanged();
    emit autoReconnectEnabledChanged();
    emit streamerModeChanged();
    emit brotherSafeDisconnectChanged();
    emit disableControllerStreamMenuShortcutChanged();
    emit colorBrightnessChanged();
    emit colorContrastChanged();
    emit colorGammaChanged();
    emit colorSaturationChanged();
    emit enhanceVibranceChanged();
    emit enhanceShadowBoostChanged();
    emit enhanceClarityChanged();
    emit enhanceHighlightRolloffChanged();
#ifdef CHIAKI_GUI_ENABLE_STEAMDECK_NATIVE
    emit verticalDeckChanged();
    emit steamDeckHapticsChanged();
#endif
#ifdef CHIAKI_GUI_ENABLE_SPEEX
    emit speechProcessingChanged();
    emit noiseSuppressLevelChanged();
    emit echoSuppressLevelChanged();
#endif
    emit displayTargetContrastChanged();
    emit displayTargetPeakChanged();
    emit displayTargetPrimChanged();
    emit displayTargetTrcChanged();
    emit fullscreenDoubleClickChanged();
    emit fpsLocalPS4Changed();
    emit fpsRemotePS4Changed();
    emit fpsLocalPS5Changed();
    emit fpsRemotePS5Changed();
    emit bitrateLocalPS4Changed();
    emit bitrateRemotePS4Changed();
    emit bitrateLocalPS5Changed();
    emit bitrateRemotePS5Changed();
    emit codecLocalPS5Changed();
    emit codecRemotePS5Changed();
    emit qualityPresetStateChanged();
    emit audioBufferSizeChanged();
    emit audioVolumeChanged();
    emit micVolumeChanged();
    emit audioOutDeviceChanged();
    emit audioInDeviceChanged();
    emit wifiDroppedNotifChanged();
    emit skipUpnpChanged();
    emit portGuessingEnabledChanged();
    emit portGuessCountChanged();
    emit portGuessSocketCountChanged();
    emit decoderChanged();
    emit windowTypeChanged();
    emit customResolutionWidthChanged();
    emit customResolutionHeightChanged();
    emit sZoomFactorChanged();
    emit videoPresetChanged();
    emit rendererBackendChanged();
    emit vulkanDeferredSwapChanged();
    emit autoConnectMacChanged();
    emit audioDevicesChanged();
    emit registeredHostsChanged();
    emit psnAuthTokenChanged();
    emit psnRefreshTokenChanged();
    emit psnAuthTokenExpiryChanged();
    emit psnAccountIdChanged();
    emit mouseTouchEnabledChanged();
    emit mouseToStickEnabledChanged();
    emit mouseToStickSensitivityChanged();
    emit mouseToStickDeadzoneChanged();
    emit mouseToStickSmoothingChanged();
    emit mouseToStickYScaleChanged();
    emit mouseToStickAdsScaleChanged();
    emit mouseToStickCurveChanged();
    emit mouseToStickInvertYChanged();
    emit mouseToStickShowDebugChanged();
    emit mouseToStickForwardActionChanged();
    emit mouseToStickBackActionChanged();
    emit keyboardEnabledChanged();
    emit dpadTouchEnabledChanged();
    emit iDROnFECFailureEnabledChanged();
    emit adaptiveReorderEnabledChanged();
    emit udpQosEnabledChanged();
    emit dpadTouchIncrementChanged();
    emit dpadTouchShortcut1Changed();
    emit dpadTouchShortcut2Changed();
    emit dpadTouchShortcut3Changed();
    emit dpadTouchShortcut4Changed();
    emit streamMenuEnabledChanged();
    emit streamMenuShortcut1Changed();
    emit streamMenuShortcut2Changed();
    emit streamMenuShortcut3Changed();
    emit streamMenuShortcut4Changed();
    emit cropShortcutEnabledChanged();
    emit cropShortcut1Changed();
    emit cropShortcut2Changed();
    emit cropShortcut3Changed();
    emit cropShortcut4Changed();
    emit controllerMappingChanged();
    emit packetLossReportedMaxChanged();
    emit currentProfileChanged();
    emit profilesChanged();
    refreshAllPlaceboKeys();
}

void QmlSettings::refreshAllPlaceboKeys()
{
    emit directFrameMappingChanged();
    emit placeboUpscalerChanged();
    emit placeboPlaneUpscalerChanged();
    emit placeboDownscalerChanged();
    emit placeboPlaneDownscalerChanged();
    emit placeboFrameMixerChanged();
    emit placeboDeinterlaceEnabledChanged();
    emit placeboDeinterlacePresetChanged();
    emit placeboDeinterlaceAlgorithmChanged();
    emit placeboDeinterlaceSkipSpatialChanged();
    emit placeboAntiringingStrengthChanged();
    emit placeboDebandEnabledChanged();
    emit placeboDebandPresetChanged();
    emit placeboDebandIterationsChanged();
    emit placeboDebandThresholdChanged();
    emit placeboDebandRadiusChanged();
    emit placeboDebandGrainChanged();
    emit placeboSigmoidEnabledChanged();
    emit placeboSigmoidPresetChanged();
    emit placeboSigmoidCenterChanged();
    emit placeboSigmoidSlopeChanged();
    emit placeboColorAdjustmentEnabledChanged();
    emit placeboColorAdjustmentPresetChanged();
    emit placeboColorAdjustmentBrightnessChanged();
    emit placeboColorAdjustmentContrastChanged();
    emit placeboColorAdjustmentSaturationChanged();
    emit placeboColorAdjustmentHueChanged();
    emit placeboColorAdjustmentGammaChanged();
    emit placeboColorAdjustmentTemperatureChanged();
    emit placeboPeakDetectionEnabled();
    emit placeboPeakDetectionPresetChanged();
    emit placeboPeakDetectionPeakSmoothingPeriodChanged();
    emit placeboPeakDetectionSceneThresholdLowChanged();
    emit placeboPeakDetectionSceneThresholdHighChanged();
    emit placeboPeakDetectionPeakPercentileChanged();
    emit placeboPeakDetectionBlackCutoffChanged();
    emit placeboPeakDetectionAllowDelayedPeakChanged();
    emit placeboColorMappingEnabledChanged();
    emit placeboColorMappingPresetChanged();
    emit placeboGamutMappingFunctionChanged();
    emit placeboGamutMappingPerceptualDeadzoneChanged();
    emit placeboGamutMappingPerceptualStrengthChanged();
    emit placeboGamutMappingColorimetricGammaChanged();
    emit placeboGamutMappingSoftClipKneeChanged();
    emit placeboGamutMappingSoftClipDesatChanged();
    emit placeboGamutMappingLut3dSizeIChanged();
    emit placeboGamutMappingLut3dSizeCChanged();
    emit placeboGamutMappingLut3dSizeHChanged();
    emit placeboGamutMappingLut3dTricubicEnabledChanged();
    emit placeboGamutMappingGamutExpansionEnabledChanged();
    emit placeboToneMappingFunctionChanged();
    emit placeboToneMappingKneeAdaptationChanged();
    emit placeboToneMappingKneeMinimumChanged();
    emit placeboToneMappingKneeMaximumChanged();
    emit placeboToneMappingKneeDefaultChanged();
    emit placeboToneMappingKneeOffsetChanged();
    emit placeboToneMappingSlopeTuningChanged();
    emit placeboToneMappingSlopeOffsetChanged();
    emit placeboToneMappingSplineContrastChanged();
    emit placeboToneMappingReinhardContrastChanged();
    emit placeboToneMappingLinearKneeChanged();
    emit placeboToneMappingExposureChanged();
    emit placeboToneMappingInverseToneMappingEnabledChanged();
    emit placeboToneMappingMetadataChanged();
    emit placeboToneMappingToneLutSizeChanged();
    emit placeboToneMappingContrastRecoveryChanged();
    emit placeboChanged();
}

void QmlSettings::exportSettings()
{
    QString profile = settings->GetCurrentProfile();
    if(profile.isEmpty())
        profile = "Default";
    QString fileName = QFileDialog::getSaveFileName(QApplication::focusWidget(), tr("Export %1 Profile To File").arg(profile),
                                                    QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) + "/chiaki-ng-" + profile,
                                                    tr("Settings files (*.ini)"),
                                                    nullptr,
                                                    QFileDialog::DontUseNativeDialog | QFileDialog::DontConfirmOverwrite);
    if(fileName.isEmpty())
        return;
    settings->ExportSettings(std::move(fileName));
}

void QmlSettings::importSettings()
{
    QString fileName = QFileDialog::getOpenFileName(QApplication::focusWidget(), tr("Import Profile From File"),
                                                    QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                                    tr("Settings files (*.ini)"),
                                                    nullptr,
                                                    QFileDialog::DontUseNativeDialog);
    if(fileName.isEmpty())
        return;
    settings->ImportSettings(std::move(fileName));
    refreshAllKeys();
}

QString QmlSettings::chooseSteamBasePath()
{
    QString fileName = QFileDialog::getExistingDirectory(QApplication::focusWidget(), tr("Choose Steam Base Path"),
                                                    QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                                    QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks | QFileDialog::DontUseNativeDialog);
    printf("Chosen filename: %s", fileName.toUtf8().constData());
    return fileName;
}

void QmlSettings::exportPlaceboSettings()
{
    QString fileName = QFileDialog::getSaveFileName(QApplication::focusWidget(), tr("Export Placebo Renderer Settings To File"),
                                                    QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) + "/chiaki-ng-placebo",
                                                    tr("Settings files (*.ini)"),
                                                    nullptr,
                                                    QFileDialog::DontUseNativeDialog | QFileDialog::DontConfirmOverwrite);
    if(fileName.isEmpty())
        return;
    settings->ExportPlaceboSettings(std::move(fileName));
}

void QmlSettings::importPlaceboSettings()
{
    QString fileName = QFileDialog::getOpenFileName(QApplication::focusWidget(), tr("Import Placebo Renderer Settings From File"),
                                                    QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                                    tr("Settings files (*.ini)"),
                                                    nullptr,
                                                    QFileDialog::DontUseNativeDialog);
    if(fileName.isEmpty())
        return;
    settings->ImportPlaceboSettings(std::move(fileName));;
    refreshAllPlaceboKeys();
}
