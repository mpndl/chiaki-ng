// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include <settings.h>
#include <SDL.h>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QKeySequence>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cmath>

#include <chiaki/config.h>

#define SETTINGS_VERSION 2
static const int PORT_GUESS_COUNT_DEFAULT = 75;
static const int PORT_GUESS_SOCKS_DEFAULT = 250;

static const QMap<PlaceboFrameMixer, QString> placebo_frame_mixer_values = {
	{ PlaceboFrameMixer::None, "none" },
	{ PlaceboFrameMixer::Oversample, "oversample" },
	{ PlaceboFrameMixer::Hermite, "hermite" },
	{ PlaceboFrameMixer::Linear, "linear" },
	{ PlaceboFrameMixer::Cubic, "cubic" },
};

static const PlaceboFrameMixer placebo_frame_mixer_default = PlaceboFrameMixer::None;

static const QMap<QString, PlaceboFrameMixer> placebo_frame_mixer_lookup = {
	{ "none", PlaceboFrameMixer::None },
	{ "oversample", PlaceboFrameMixer::Oversample },
	{ "hermite", PlaceboFrameMixer::Hermite },
	{ "linear", PlaceboFrameMixer::Linear },
	{ "cubic", PlaceboFrameMixer::Cubic },
};

static const QMap<PlaceboDeinterlacePreset, QString> placebo_deinterlace_preset_values = {
	{ PlaceboDeinterlacePreset::Default, "default" },
};

static const PlaceboDeinterlacePreset placebo_deinterlace_preset_default = PlaceboDeinterlacePreset::Default;

static const QMap<QString, PlaceboDeinterlacePreset> placebo_deinterlace_preset_lookup = {
	{ "default", PlaceboDeinterlacePreset::Default },
};

static const QMap<PlaceboDeinterlaceAlgorithm, QString> placebo_deinterlace_algo_values = {
	{ PlaceboDeinterlaceAlgorithm::Weave, "weave" },
	{ PlaceboDeinterlaceAlgorithm::Bob, "bob" },
	{ PlaceboDeinterlaceAlgorithm::Yadif, "yadif" },
	{ PlaceboDeinterlaceAlgorithm::Bwdif, "bwdif" },
};

static const PlaceboDeinterlaceAlgorithm placebo_deinterlace_algo_default = PlaceboDeinterlaceAlgorithm::Yadif;

static const QMap<QString, PlaceboDeinterlaceAlgorithm> placebo_deinterlace_algo_lookup = {
	{ "weave", PlaceboDeinterlaceAlgorithm::Weave },
	{ "bob", PlaceboDeinterlaceAlgorithm::Bob },
	{ "yadif", PlaceboDeinterlaceAlgorithm::Yadif },
	{ "bwdif", PlaceboDeinterlaceAlgorithm::Bwdif },
};

static const QString frame_mixer_key = QStringLiteral("settings/placebo_frame_mixer");

static void MigrateSettingsTo2(QSettings *settings)
{
	QList<QMap<QString, QVariant>> hosts;
	int count = settings->beginReadArray("registered_hosts");
	for(int i=0; i<count; i++)
	{
		settings->setArrayIndex(i);
		QMap<QString, QVariant> host;
		for(QString k : settings->allKeys())
			host[k] = settings->value(k);
		hosts.append(host);
	}
	settings->endArray();
	settings->remove("registered_hosts");
	settings->beginWriteArray("registered_hosts");
	int i=0;
	for(const auto &host : hosts)
	{
		settings->setArrayIndex(i);
		settings->setValue("target", (int)CHIAKI_TARGET_PS4_10);
		for(auto it = host.constBegin(); it != host.constEnd(); it++)
		{
			QString k = it.key();
			if(k == "ps4_nickname")
				k = "server_nickname";
			else if(k == "ps4_mac")
				k = "server_mac";
			settings->setValue(k, it.value());
		}
		i++;
	}
	settings->endArray();

	QString hw_decoder = settings->value("settings/hw_decode_engine").toString();
	settings->remove("settings/hw_decode_engine");
	if(hw_decoder != "none")
		settings->setValue("settings/hw_decoder", hw_decoder);
}

static void MigrateSettings(QSettings *settings)
{
	int version_prev = settings->value("version", 0).toInt();
	if(version_prev < 1)
		return;
	if(version_prev > SETTINGS_VERSION)
	{
		CHIAKI_LOGE(NULL, "Settings version %d is higher than application one (%d)", version_prev, SETTINGS_VERSION);
		return;
	}
	while(version_prev < SETTINGS_VERSION)
	{
		version_prev++;
		switch(version_prev)
		{
			case 2:
				CHIAKI_LOGI(NULL, "Migrating settings to 2");
				MigrateSettingsTo2(settings);
				break;
			default:
				break;
		}
	}
}

static void InitializePlaceboSettings(QSettings *settings)
{
	if(settings->contains("placebo_settings/version"))
		return;
	settings->beginGroup("placebo_settings");
	settings->setValue("version", "0");
	settings->setValue("upscaler", "ewa_lanczos");
	settings->setValue("deinterlace", "no");
	settings->setValue("deinterlace_preset", "default");
	settings->setValue("deinterlace_algo", "yadif");
	settings->setValue("deinterlace_skip_spatial", "no");
	settings->setValue("deband", "yes");
	settings->setValue("peak_detect_preset", "high_quality");
	settings->setValue("color_map_preset", "high_quality");
	settings->setValue("contrast_recovery", 0.3);
	settings->setValue("peak_percentile", 99.995);
	settings->endGroup();
}

static void MigrateLegacyFrameMixerSetting(QSettings *settings, QSettings *placebo_settings,
                                           const QStringList *profiles = nullptr, bool allowOverwrite = false)
{
	if (!settings || !placebo_settings)
		return;
	if (settings->contains(frame_mixer_key) && !allowOverwrite)
		return;

	placebo_settings->beginGroup("placebo_settings");
	if (!placebo_settings->contains("frame_mixer")) {
		placebo_settings->endGroup();
		return;
	}
	const QString legacy = placebo_settings->value("frame_mixer").toString().trimmed().toLower();
	if (legacy.isEmpty()) {
		placebo_settings->endGroup();
		return;
	}
	const auto it = placebo_frame_mixer_lookup.constFind(legacy);
	if (it == placebo_frame_mixer_lookup.constEnd()) {
		placebo_settings->endGroup();
		return;
	}
	const QString mapped = placebo_frame_mixer_values[it.value()];

	auto apply_frame_mixer = [&](QSettings &target) {
		if (!allowOverwrite && target.contains(frame_mixer_key))
			return;
		target.setValue(frame_mixer_key, mapped);
	};

	apply_frame_mixer(*settings);
	if (profiles) {
		for (const QString &profile : *profiles) {
			QSettings profile_settings(QCoreApplication::organizationName(),
			                           QStringLiteral("%1-%2").arg(QCoreApplication::applicationName(), profile));
			apply_frame_mixer(profile_settings);
		}
	}

	placebo_settings->remove("frame_mixer");
	placebo_settings->endGroup();
}

static void MigrateVideoProfile(QSettings *settings)
{
	if(settings->contains("settings/resolution"))
	{
		settings->setValue("settings/resolution_local_ps5", settings->value("settings/resolution"));
		settings->remove("settings/resolution");
	}
	if(settings->contains("settings/fps"))
	{
		settings->setValue("settings/fps_local_ps5", settings->value("settings/fps"));
		settings->remove("settings/fps");
	}
	if(settings->contains("settings/codec"))
	{
		settings->setValue("settings/codec_local_ps5", settings->value("settings/codec"));
		settings->remove("settings/codec");
	}
	if(settings->contains("settings/bitrate"))
	{
		settings->setValue("settings/bitrate_local_ps5", settings->value("settings/bitrate"));
		settings->remove("settings/bitrate");
	}
}

static void MigrateHeavySpatialPreset(QSettings *settings)
{
	if(!settings)
		return;
	const QString migration_key = QStringLiteral("settings/heavy_spatial_preset_reset");
	if(settings->value(migration_key, false).toBool())
		return;
	const QString preset = settings->value("settings/placebo_preset").toString();
	if(preset == QLatin1String("high_quality_spatial") ||
	   preset == QLatin1String("high_quality_advanced_spatial"))
	{
		CHIAKI_LOGI(NULL, "Resetting removed heavy spatial render preset to Default");
		settings->setValue("settings/placebo_preset", "default");
	}
	settings->setValue(migration_key, true);
}

static void MigrateControllerMappings(QSettings *settings)
{
	QList<QMap<QString, QString>> mappings;
	int count = settings->beginReadArray("controller_mappings");
	for(int i=0; i<count; i++)
	{
		settings->setArrayIndex(i);
		QMap<QString, QString> mapping;
		for(QString k : settings->allKeys())
			mapping.insert(k, settings->value(k).toString());
		mappings.append(mapping);
	}
	settings->endArray();

	settings->beginWriteArray("controller_mappings");
	int i=0;
	for(const auto &mapping : mappings)
	{
		settings->setArrayIndex(i);
		for(auto it = mapping.constBegin(); it != mapping.constEnd(); it++)
		{
			QString k = it.key();
			// change old guid field to new vidpid
			if(k == "guid")
			{
				k = "vidpid";
				settings->remove("guid");
				if(settings->value("vidpid").toString().isEmpty())
					settings->setValue(k, it.value());
			}
			if(k == "vidpid")
			{
				// move decimal vid/pid to hexadecimal vid/pid
				if(it.value().contains(":") && !it.value().contains("x"))
				{
					QStringList ids = it.value().split(u':');
					if(ids.length() == 2)
					{
						auto vid = ids.at(0).toUInt();
						auto pid = ids.at(1).toUInt();
						QString vid_pid = QString("0x%1:0x%2").arg(vid, 4, 16, QChar('0')).arg(pid, 4, 16, QChar('0'));
						settings->setValue(k, vid_pid);
					}
				}
			}
		}
		i++;
	}
	settings->endArray();
}

static const QString split_crop_presets_key = QStringLiteral("settings/split_crop_presets");

static QJsonArray splitCropPresetsToJsonArray(const QList<SplitCropPreset> &presets)
{
	QJsonArray array;
	for(const auto &preset : presets)
	{
		QJsonObject obj;
		obj.insert(QStringLiteral("name"), preset.name);
		obj.insert(QStringLiteral("x"), preset.rect.x());
		obj.insert(QStringLiteral("y"), preset.rect.y());
		obj.insert(QStringLiteral("w"), preset.rect.width());
		obj.insert(QStringLiteral("h"), preset.rect.height());
		obj.insert(QStringLiteral("fill"), preset.fill);
		obj.insert(QStringLiteral("verticalStretch"), preset.vertical_stretch);
		array.append(obj);
	}
	return array;
}

static QRectF clampSplitCropRect(const QRectF &rect)
{
	const qreal min_size = 0.05;
	if(!qIsFinite(rect.x()) || !qIsFinite(rect.y()) ||
		!qIsFinite(rect.width()) || !qIsFinite(rect.height()))
		return QRectF(0.25, 0.50, 0.50, 0.50);
	const QRectF normalized = rect.normalized();
	const qreal x = qBound<qreal>(0.0, normalized.x(), 1.0 - min_size);
	const qreal y = qBound<qreal>(0.0, normalized.y(), 1.0 - min_size);
	const qreal w = qBound<qreal>(min_size, normalized.width(), 1.0 - x);
	const qreal h = qBound<qreal>(min_size, normalized.height(), 1.0 - y);
	return QRectF(x, y, w, h);
}

static double clampSplitVerticalStretch(double stretch)
{
	if(!qIsFinite(stretch))
		return 1.0;
	const double clamped = qBound(1.0, stretch, 2.0);
	return std::round(clamped * 20.0) / 20.0;
}

static QList<SplitCropPreset> splitCropPresetsFromJson(const QString &json)
{
	QList<SplitCropPreset> presets;
	QJsonParseError parse_error;
	const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &parse_error);
	if(parse_error.error != QJsonParseError::NoError || !doc.isArray())
		return presets;
	for(const auto &value : doc.array())
	{
		if(!value.isObject())
			continue;
		const QJsonObject obj = value.toObject();
		SplitCropPreset preset;
		preset.name = obj.value(QStringLiteral("name")).toString().trimmed();
		if(preset.name.isEmpty())
			preset.name = QStringLiteral("Preset");
		const QRectF rect(obj.value(QStringLiteral("x")).toDouble(0.25),
			obj.value(QStringLiteral("y")).toDouble(0.50),
			obj.value(QStringLiteral("w")).toDouble(0.50),
			obj.value(QStringLiteral("h")).toDouble(0.50));
		preset.rect = clampSplitCropRect(rect);
		preset.fill = obj.value(QStringLiteral("fill")).toBool(false);
		preset.vertical_stretch = clampSplitVerticalStretch(obj.value(QStringLiteral("verticalStretch")).toDouble(1.0));
		presets.append(preset);
	}
	return presets;
}

static QString splitCropPresetsToJson(const QList<SplitCropPreset> &presets)
{
	return QString::fromUtf8(QJsonDocument(splitCropPresetsToJsonArray(presets)).toJson(QJsonDocument::Compact));
}

static QList<SplitCropPreset> defaultSplitCropPresets()
{
	return {
		{ QStringLiteral("MWIII (Bottom 16:9)"), QRectF(0.25, 0.50, 0.50, 0.50), false, 1.0 },
		{ QStringLiteral("MWIII (Top 16:9)"), QRectF(0.25, 0.00, 0.50, 0.50), false, 1.0 },
		{ QStringLiteral("Fortnite (Bottom Half - Fill)"), QRectF(0.00, 0.50, 1.00, 0.50), true, 1.0 },
		{ QStringLiteral("Rocket League (Bottom-Right)"), QRectF(0.50, 0.50, 0.50, 0.50), false, 1.0 },
	};
}

QList<SplitCropPreset> Settings::GetStarterSplitCropPresets()
{
	return defaultSplitCropPresets();
}

static void InitializeSplitCropPresets(QSettings *settings)
{
	if(!settings || settings->contains(split_crop_presets_key))
		return;
	QList<SplitCropPreset> presets;
	const bool has_legacy_rect = settings->contains(QStringLiteral("settings/split_crop_rect"));
	const bool has_legacy_fill = settings->contains(QStringLiteral("settings/split_crop_fill"));
	if(has_legacy_rect || has_legacy_fill)
	{
		QRectF rect(0.25, 0.50, 0.50, 0.50);
		if(has_legacy_rect)
		{
			const QStringList parts = settings->value(QStringLiteral("settings/split_crop_rect")).toString().split(QLatin1Char(','));
			if(parts.size() == 4)
			{
				bool ok_x = false, ok_y = false, ok_w = false, ok_h = false;
				const qreal x = parts.at(0).trimmed().toDouble(&ok_x);
				const qreal y = parts.at(1).trimmed().toDouble(&ok_y);
				const qreal w = parts.at(2).trimmed().toDouble(&ok_w);
				const qreal h = parts.at(3).trimmed().toDouble(&ok_h);
				if(ok_x && ok_y && ok_w && ok_h)
					rect = QRectF(x, y, w, h);
			}
		}
		const bool fill = has_legacy_fill &&
			settings->value(QStringLiteral("settings/split_crop_fill")).toBool();
		const double stretch = clampSplitVerticalStretch(
			settings->value(QStringLiteral("settings/split_vertical_stretch"), 1.0).toDouble());
		presets.append({ QStringLiteral("Saved Region"), clampSplitCropRect(rect), fill, stretch });
		// Keep the migrated legacy region and seed any starter presets that are missing.
		for(const auto &starter : defaultSplitCropPresets())
		{
			bool exists = false;
			for(const auto &existing : std::as_const(presets))
			{
				if(existing.name.compare(starter.name, Qt::CaseInsensitive) == 0)
				{
					exists = true;
					break;
				}
			}
			if(!exists)
				presets.append(starter);
		}
	}
	else
	{
		presets = defaultSplitCropPresets();
	}
	settings->setValue(split_crop_presets_key, splitCropPresetsToJson(presets));
}

Settings::Settings(const QString &conf, QObject *parent) : QObject(parent),
	time_format("yyyy-MM-dd HH:mm:ss t"),
	settings(QCoreApplication::organizationName(), conf.isEmpty() ? QCoreApplication::applicationName() : QStringLiteral("%1-%2").arg(QCoreApplication::applicationName(), conf)),
	default_settings(QCoreApplication::organizationName(), QCoreApplication::applicationName()),
	placebo_settings(QCoreApplication::organizationName(), QStringLiteral("pl_render_params"))
{
	settings.setFallbacksEnabled(false);
	MigrateSettings(&settings);
	MigrateVideoProfile(&settings);
	MigrateHeavySpatialPreset(&settings);
	MigrateControllerMappings(&settings);
	InitializeSplitCropPresets(&settings);
	manual_hosts_id_next = 0;
	settings.setValue("version", SETTINGS_VERSION);
	LoadRegisteredHosts();
	LoadHiddenHosts();
	LoadManualHosts();
	LoadControllerMappings();
	default_settings.setFallbacksEnabled(false);
	MigrateSettings(&default_settings);
	MigrateVideoProfile(&default_settings);
	default_settings.setValue("version", SETTINGS_VERSION);
	LoadProfiles();
	InitializePlaceboSettings(&placebo_settings);
	MigrateLegacyFrameMixerSetting(&settings, &placebo_settings, &profiles);
}

void Settings::ExportSettings(QString filepath)
{
	// append ini if not already added
	QFileInfo info(filepath);
	if(info.suffix().isEmpty())
		filepath += ".ini";
	QFile file(filepath);
	file.open(QIODevice::ReadWrite);
	file.close();
	QSettings settings_backup(filepath, QSettings::IniFormat);
	SaveRegisteredHosts(&settings_backup);
	SaveHiddenHosts(&settings_backup);
	SaveManualHosts(&settings_backup);
	SaveControllerMappings(&settings_backup);
    QStringList keys = settings.allKeys();
    for( QStringList::iterator i = keys.begin(); i != keys.end(); i++ )
    {
        settings_backup.setValue( *i, settings.value( *i ) );
    }
	// set hw decoder to auto since it's recommended and a platform specific decoder could cause a crash if imported on another platform
	settings_backup.setValue("settings/hw_decoder", "auto");
	settings_backup.setValue("settings/this_profile", GetCurrentProfile());
}


void Settings::ExportPlaceboSettings(QString filepath)
{
	// append ini if not already added
	QFileInfo info(filepath);
	if(info.suffix().isEmpty())
		filepath += ".ini";
	// create file if it doesn't exist
	QFile file(filepath);
	file.open(QIODevice::ReadWrite);
	file.close();
	QSettings settings_backup(filepath, QSettings::IniFormat);
    QStringList keys = placebo_settings.allKeys();
    for( QStringList::iterator i = keys.begin(); i != keys.end(); i++ )
    {
        settings_backup.setValue( *i, placebo_settings.value( *i ) );
    }
}

QMap<QString, QString> Settings::GetPlaceboValues()
{
	placebo_settings.beginGroup("placebo_settings");
	QStringList keys = placebo_settings.allKeys();
	keys.removeOne("version");
	QMap<QString, QString> placeboMap;
	foreach (const QString &key, keys)
	{
		placeboMap.insert(key, placebo_settings.value(key).toString());
	}
	placebo_settings.endGroup();
	return placeboMap;
}

void Settings::ImportSettings(QString filepath)
{
	QSettings settings_backup(filepath, QSettings::IniFormat);
	LoadRegisteredHosts(&settings_backup);
	LoadHiddenHosts(&settings_backup);
	LoadManualHosts(&settings_backup);
	LoadControllerMappings(&settings_backup);
	QString profile = settings_backup.value("settings/this_profile").toString();
	if(profile.isEmpty())
	{
		settings.clear();
		SaveRegisteredHosts();
		SaveHiddenHosts();
		SaveManualHosts();
		SaveControllerMappings();
		QStringList keys = settings_backup.allKeys();
		for( QStringList::iterator i = keys.begin(); i != keys.end(); i++ )
		{
			settings.setValue( *i, settings_backup.value( *i ) );
		}
		MigrateHeavySpatialPreset(&settings);
		MigrateLegacyFrameMixerSetting(&settings, &placebo_settings, nullptr, true);
		SetCurrentProfile(std::move(profile));
	}
	else
	{
		QSettings profile_settings(QCoreApplication::organizationName(), QStringLiteral("%1-%2").arg(QCoreApplication::applicationName(), profile));
		profile_settings.clear();
		SaveRegisteredHosts(&profile_settings);
		SaveHiddenHosts(&profile_settings);
		SaveManualHosts(&profile_settings);
		SaveControllerMappings(&profile_settings);
		QStringList keys = settings_backup.allKeys();
		for( QStringList::iterator i = keys.begin(); i != keys.end(); i++ )
		{
			profile_settings.setValue( *i, settings_backup.value( *i ) );
		}
		MigrateHeavySpatialPreset(&profile_settings);
		MigrateLegacyFrameMixerSetting(&profile_settings, &placebo_settings, nullptr, true);
		SetCurrentProfile(std::move(profile));
	}
}

void Settings::ImportPlaceboSettings(QString filepath)
{
	QSettings settings_backup(filepath, QSettings::IniFormat);
	placebo_settings.clear();
	QStringList keys = settings_backup.allKeys();
	for( QStringList::iterator i = keys.begin(); i != keys.end(); i++ )
	{
		placebo_settings.setValue( *i, settings_backup.value( *i ) );
	}
	MigrateLegacyFrameMixerSetting(&settings, &placebo_settings, nullptr, true);
}

uint32_t Settings::GetLogLevelMask()
{
	uint32_t mask = CHIAKI_LOG_ALL;
	if(!GetLogVerbose())
		mask &= ~CHIAKI_LOG_VERBOSE;
	return mask;
}

QRect Settings::GetGeometry() const
{
	return settings.value("settings/geometry", QRect()).toRect();
}

void Settings::SetGeometry(QRect geometry)
{
	settings.setValue("settings/geometry", geometry);
}

QRect Settings::GetStreamGeometry() const
{
	return settings.value("settings/stream_geometry", QRect()).toRect();
}

void Settings::SetStreamGeometry(QRect geometry)
{
	settings.setValue("settings/stream_geometry", geometry);
}

static const QMap<RumbleHapticsIntensity, QString> intensities = {
	{ RumbleHapticsIntensity::Off, "Off" },
	{ RumbleHapticsIntensity::VeryWeak, "Very weak"},
	{ RumbleHapticsIntensity::Weak, "Weak" },
	{ RumbleHapticsIntensity::Normal, "Normal" },
	{ RumbleHapticsIntensity::Strong, "Strong" },
	{ RumbleHapticsIntensity::VeryStrong, "Very Strong" }
};

static const RumbleHapticsIntensity intensity_default = RumbleHapticsIntensity::Normal;

RumbleHapticsIntensity Settings::GetRumbleHapticsIntensity() const
{
	auto s = settings.value("settings/rumble_haptics_intensity", intensities[intensity_default]).toString();
	return intensities.key(s, intensity_default);
}

void Settings::SetRumbleHapticsIntensity(RumbleHapticsIntensity intensity)
{
	settings.setValue("settings/rumble_haptics_intensity", intensities[intensity]);
}

static const QMap<ChiakiVideoResolutionPreset, QString> resolutions = {
	{ CHIAKI_VIDEO_RESOLUTION_PRESET_360p, "360p" },
	{ CHIAKI_VIDEO_RESOLUTION_PRESET_540p, "540p" },
	{ CHIAKI_VIDEO_RESOLUTION_PRESET_720p, "720p" },
	{ CHIAKI_VIDEO_RESOLUTION_PRESET_1080p, "1080p" }
};

static const ChiakiVideoResolutionPreset resolution_default_ps4 = CHIAKI_VIDEO_RESOLUTION_PRESET_720p;
static const ChiakiVideoResolutionPreset resolution_default_ps5_local = CHIAKI_VIDEO_RESOLUTION_PRESET_1080p;
static const ChiakiVideoResolutionPreset resolution_default_ps5_remote = CHIAKI_VIDEO_RESOLUTION_PRESET_720p;

ChiakiVideoResolutionPreset Settings::GetResolutionLocalPS4() const
{
	auto s = settings.value("settings/resolution_local_ps4", resolutions[resolution_default_ps4]).toString();
	return resolutions.key(s, resolution_default_ps4);
}

ChiakiVideoResolutionPreset Settings::GetResolutionRemotePS4() const
{
	auto s = settings.value("settings/resolution_remote_ps4", resolutions[resolution_default_ps4]).toString();
	return resolutions.key(s, resolution_default_ps4);
}

ChiakiVideoResolutionPreset Settings::GetResolutionLocalPS5() const
{
	auto s = settings.value("settings/resolution_local_ps5", resolutions[resolution_default_ps5_local]).toString();
	return resolutions.key(s, resolution_default_ps5_local);
}

ChiakiVideoResolutionPreset Settings::GetResolutionRemotePS5() const
{
	auto s = settings.value("settings/resolution_remote_ps5", resolutions[resolution_default_ps5_remote]).toString();
	return resolutions.key(s, resolution_default_ps5_remote);
}

void Settings::SetResolutionLocalPS4(ChiakiVideoResolutionPreset resolution)
{
	settings.setValue("settings/resolution_local_ps4", resolutions[resolution]);
}

void Settings::SetResolutionRemotePS4(ChiakiVideoResolutionPreset resolution)
{
	settings.setValue("settings/resolution_remote_ps4", resolutions[resolution]);
}

void Settings::SetResolutionLocalPS5(ChiakiVideoResolutionPreset resolution)
{
	settings.setValue("settings/resolution_local_ps5", resolutions[resolution]);
}

void Settings::SetResolutionRemotePS5(ChiakiVideoResolutionPreset resolution)
{
	settings.setValue("settings/resolution_remote_ps5", resolutions[resolution]);
}

static const QMap<ChiakiVideoFPSPreset, int> fps_values = {
	{ CHIAKI_VIDEO_FPS_PRESET_30, 30 },
	{ CHIAKI_VIDEO_FPS_PRESET_60, 60 }
};

static const ChiakiVideoFPSPreset fps_default = CHIAKI_VIDEO_FPS_PRESET_60;

ChiakiVideoFPSPreset Settings::GetFPSLocalPS4() const
{
	auto v = settings.value("settings/fps_local_ps4", fps_values[fps_default]).toInt();
	return fps_values.key(v, fps_default);
}

ChiakiVideoFPSPreset Settings::GetFPSRemotePS4() const
{
	auto v = settings.value("settings/fps_remote_ps4", fps_values[fps_default]).toInt();
	return fps_values.key(v, fps_default);
}

ChiakiVideoFPSPreset Settings::GetFPSLocalPS5() const
{
	auto v = settings.value("settings/fps_local_ps5", fps_values[fps_default]).toInt();
	return fps_values.key(v, fps_default);
}

ChiakiVideoFPSPreset Settings::GetFPSRemotePS5() const
{
	auto v = settings.value("settings/fps_remote_ps5", fps_values[fps_default]).toInt();
	return fps_values.key(v, fps_default);
}

void Settings::SetFPSLocalPS4(ChiakiVideoFPSPreset fps)
{
	settings.setValue("settings/fps_local_ps4", fps_values[fps]);
}

void Settings::SetFPSRemotePS4(ChiakiVideoFPSPreset fps)
{
	settings.setValue("settings/fps_remote_ps4", fps_values[fps]);
}

void Settings::SetFPSLocalPS5(ChiakiVideoFPSPreset fps)
{
	settings.setValue("settings/fps_local_ps5", fps_values[fps]);
}

void Settings::SetFPSRemotePS5(ChiakiVideoFPSPreset fps)
{
	settings.setValue("settings/fps_remote_ps5", fps_values[fps]);
}

unsigned int Settings::GetBitrateLocalPS4() const
{
	return settings.value("settings/bitrate_local_ps4", 100000).toUInt();
}

unsigned int Settings::GetBitrateRemotePS4() const
{
	return settings.value("settings/bitrate_remote_ps4", 0).toUInt();
}

unsigned int Settings::GetBitrateLocalPS5() const
{
	return settings.value("settings/bitrate_local_ps5", 100000).toUInt();
}

unsigned int Settings::GetBitrateRemotePS5() const
{
	return settings.value("settings/bitrate_remote_ps5", 0).toUInt();
}

void Settings::SetBitrateLocalPS4(unsigned int bitrate)
{
	settings.setValue("settings/bitrate_local_ps4", bitrate);
}

void Settings::SetBitrateRemotePS4(unsigned int bitrate)
{
	settings.setValue("settings/bitrate_remote_ps4", bitrate);
}

void Settings::SetBitrateLocalPS5(unsigned int bitrate)
{
	settings.setValue("settings/bitrate_local_ps5", bitrate);
}

void Settings::SetBitrateRemotePS5(unsigned int bitrate)
{
	settings.setValue("settings/bitrate_remote_ps5", bitrate);
}

static const QMap<ChiakiCodec, QString> codecs = {
	{ CHIAKI_CODEC_H264, "h264" },
	{ CHIAKI_CODEC_H265, "h265" },
	{ CHIAKI_CODEC_H265_HDR, "h265_hdr" }
};

static const ChiakiCodec codec_default_ps5 = CHIAKI_CODEC_H265;
static const ChiakiCodec codec_default_ps4 = CHIAKI_CODEC_H264;

static ChiakiCodec clampCodecForBackend(RenderBackend backend, ChiakiCodec codec)
{
	if (backend == RenderBackend::OpenGL && codec == CHIAKI_CODEC_H265_HDR)
		return CHIAKI_CODEC_H265;
	return codec;
}

ChiakiCodec Settings::GetCodecPS4() const
{
	auto v = settings.value("settings/codec_ps4", codecs[codec_default_ps4]).toString();
	auto codec = codecs.key(v, codec_default_ps4);
	return codec;
}

ChiakiCodec Settings::GetCodecLocalPS5() const
{
	auto v = settings.value("settings/codec_local_ps5", codecs[codec_default_ps5]).toString();
	auto codec = codecs.key(v, codec_default_ps5);
	return clampCodecForBackend(GetRenderBackend(), codec);
}

ChiakiCodec Settings::GetCodecRemotePS5() const
{
	auto v = settings.value("settings/codec_remote_ps5", codecs[codec_default_ps5]).toString();
	auto codec = codecs.key(v, codec_default_ps5);
	return clampCodecForBackend(GetRenderBackend(), codec);
}

void Settings::SetCodecPS4(ChiakiCodec codec)
{
	settings.setValue("settings/codec_ps4", codecs[codec]);
}

void Settings::SetCodecLocalPS5(ChiakiCodec codec)
{
	settings.setValue("settings/codec_local_ps5", codecs[codec]);
}

void Settings::SetCodecRemotePS5(ChiakiCodec codec)
{
	settings.setValue("settings/codec_remote_ps5", codecs[codec]);
}

unsigned int Settings::GetAudioBufferSizeDefault() const
{
	return 9600;
}

unsigned int Settings::GetAudioBufferSizeRaw() const
{
	return settings.value("settings/audio_buffer_size", 0).toUInt();
}

static const QMap<Decoder, QString> decoder_values = {
	{ Decoder::Ffmpeg, "ffmpeg" },
	{ Decoder::Pi, "pi" }
};

static const Decoder decoder_default = Decoder::Pi;

Decoder Settings::GetDecoder() const
{
#if CHIAKI_LIB_ENABLE_PI_DECODER
	auto v = settings.value("settings/decoder", decoder_values[decoder_default]).toString();
	return decoder_values.key(v, decoder_default);
#else
	return Decoder::Ffmpeg;
#endif
}

void Settings::SetDecoder(Decoder decoder)
{
	settings.setValue("settings/decoder", decoder_values[decoder]);
}

static const QMap<PlaceboPreset, QString> placebo_preset_values = {
	{ PlaceboPreset::Fast, "fast" },
	{ PlaceboPreset::Default, "default" },
	{ PlaceboPreset::HighQuality, "high_quality" },
	{ PlaceboPreset::HighQualitySpatial, "high_quality_spatial" },
	{ PlaceboPreset::HighQualityAdvancedSpatial, "high_quality_advanced_spatial" },
	{ PlaceboPreset::Custom, "custom" }
};

static const PlaceboPreset placebo_preset_default = PlaceboPreset::Default;

PlaceboPreset Settings::GetPlaceboPreset() const
{
	auto v = settings.value("settings/placebo_preset", placebo_preset_values[placebo_preset_default]).toString();
	return placebo_preset_values.key(v, placebo_preset_default);
}

void Settings::SetPlaceboPreset(PlaceboPreset preset)
{
	settings.setValue("settings/placebo_preset", placebo_preset_values[preset]);
}

static const QMap<RenderBackend, QString> render_backend_values = {
	{ RenderBackend::Vulkan, "vulkan" },
	{ RenderBackend::OpenGL, "opengl" },
};

static const RenderBackend render_backend_default = RenderBackend::Vulkan;

RenderBackend Settings::GetRenderBackend() const
{
	auto v = settings.value("settings/render_backend", render_backend_values[render_backend_default]).toString();
	return render_backend_values.key(v, render_backend_default);
}

void Settings::SetRenderBackend(RenderBackend backend)
{
	if (GetRenderBackend() == backend)
		 return;

	settings.setValue("settings/render_backend",
			    render_backend_values.value(backend, render_backend_values[render_backend_default]));
}

void Settings::Sync()
{
	settings.sync();
	default_settings.sync();
	placebo_settings.sync();
}

float Settings::GetZoomFactor() const
{
	return settings.value("settings/zoom_factor", -1).toFloat();
}

void Settings::SetZoomFactor(float factor)
{
	settings.setValue("settings/zoom_factor", QString("%1").arg(factor, 0, 'f', 2));
}

QRectF Settings::GetSplitCropRect() const
{
	const QStringList parts = settings.value("settings/split_crop_rect",
			QStringLiteral("0.25,0.50,0.50,0.50")).toString().split(QLatin1Char(','));
	if (parts.size() != 4)
		return QRectF(0.25, 0.50, 0.50, 0.50);
	bool ok_x = false, ok_y = false, ok_w = false, ok_h = false;
	const qreal x = parts.at(0).trimmed().toDouble(&ok_x);
	const qreal y = parts.at(1).trimmed().toDouble(&ok_y);
	const qreal w = parts.at(2).trimmed().toDouble(&ok_w);
	const qreal h = parts.at(3).trimmed().toDouble(&ok_h);
	if (!ok_x || !ok_y || !ok_w || !ok_h)
		return QRectF(0.25, 0.50, 0.50, 0.50);
	return QRectF(x, y, w, h);
}

void Settings::SetSplitCropRect(const QRectF &rect)
{
	settings.setValue("settings/split_crop_rect",
			QStringLiteral("%1,%2,%3,%4")
				.arg(rect.x(), 0, 'f', 6)
				.arg(rect.y(), 0, 'f', 6)
				.arg(rect.width(), 0, 'f', 6)
				.arg(rect.height(), 0, 'f', 6));
}

double Settings::GetSplitVerticalStretch() const
{
	return clampSplitVerticalStretch(settings.value("settings/split_vertical_stretch", 1.0).toDouble());
}

void Settings::SetSplitVerticalStretch(double stretch)
{
	settings.setValue("settings/split_vertical_stretch", clampSplitVerticalStretch(stretch));
}

QList<SplitCropPreset> Settings::GetSplitCropPresets() const
{
	const QString json = settings.value(split_crop_presets_key).toString();
	return splitCropPresetsFromJson(json);
}

void Settings::SetSplitCropPresets(const QList<SplitCropPreset> &presets)
{
	settings.setValue(split_crop_presets_key, splitCropPresetsToJson(presets));
}

float Settings::GetColorBrightness() const
{
	const float v = settings.value("settings/colorBrightness", 0.0f).toFloat();
	return std::clamp(v, -0.5f, 0.5f);
}

void Settings::SetColorBrightness(float brightness)
{
	const float v = std::clamp(brightness, -0.5f, 0.5f);
	settings.setValue("settings/colorBrightness", QString::number(v, 'f', 2));
}

float Settings::GetColorContrast() const
{
	const float v = settings.value("settings/colorContrast", 1.0f).toFloat();
	return std::clamp(v, 0.5f, 2.0f);
}

void Settings::SetColorContrast(float contrast)
{
	const float v = std::clamp(contrast, 0.5f, 2.0f);
	settings.setValue("settings/colorContrast", QString::number(v, 'f', 2));
}

float Settings::GetColorGamma() const
{
	const float v = settings.value("settings/colorGamma", 1.0f).toFloat();
	return std::clamp(v, 0.5f, 2.0f);
}

void Settings::SetColorGamma(float gamma)
{
	const float v = std::clamp(gamma, 0.5f, 2.0f);
	settings.setValue("settings/colorGamma", QString::number(v, 'f', 2));
}

float Settings::GetColorSaturation() const
{
	const float v = settings.value("settings/colorSaturation", 1.0f).toFloat();
	return std::clamp(v, 0.0f, 2.0f);
}

void Settings::SetColorSaturation(float saturation)
{
	const float v = std::clamp(saturation, 0.0f, 2.0f);
	settings.setValue("settings/colorSaturation", QString::number(v, 'f', 2));
}

void Settings::ResetColorAdjustments()
{
	SetColorBrightness(0.0f);
	SetColorContrast(1.0f);
	SetColorGamma(1.0f);
	SetColorSaturation(1.0f);
	SetRcasSharpness(0.0f);
	SetEnhanceVibrance(0.0f);
	SetEnhanceShadowBoost(0.0f);
	SetEnhanceClarity(0.0f);
	SetEnhanceHighlightRolloff(0.0f);
}

float Settings::GetRcasSharpness() const
{
	const float v = settings.value("settings/rcasSharpness", 0.0f).toFloat();
	return std::clamp(v, 0.0f, 1.0f);
}

void Settings::SetRcasSharpness(float sharpness)
{
	const float v = std::clamp(sharpness, 0.0f, 1.0f);
	settings.setValue("settings/rcasSharpness", QString::number(v, 'f', 2));
}

float Settings::GetEnhanceVibrance() const
{
	const float v = settings.value("settings/enhanceVibrance", 0.0f).toFloat();
	return std::clamp(v, 0.0f, 1.0f);
}

void Settings::SetEnhanceVibrance(float vibrance)
{
	const float v = std::clamp(vibrance, 0.0f, 1.0f);
	settings.setValue("settings/enhanceVibrance", QString::number(v, 'f', 2));
}

float Settings::GetEnhanceShadowBoost() const
{
	const float v = settings.value("settings/enhanceShadowBoost", 0.0f).toFloat();
	return std::clamp(v, 0.0f, 1.0f);
}

void Settings::SetEnhanceShadowBoost(float shadow_boost)
{
	const float v = std::clamp(shadow_boost, 0.0f, 1.0f);
	settings.setValue("settings/enhanceShadowBoost", QString::number(v, 'f', 2));
}

float Settings::GetEnhanceClarity() const
{
	const float v = settings.value("settings/enhanceClarity", 0.0f).toFloat();
	return std::clamp(v, 0.0f, 1.0f);
}

void Settings::SetEnhanceClarity(float clarity)
{
	const float v = std::clamp(clarity, 0.0f, 1.0f);
	settings.setValue("settings/enhanceClarity", QString::number(v, 'f', 2));
}

float Settings::GetEnhanceHighlightRolloff() const
{
	const float v = settings.value("settings/enhanceHighlightRolloff", 0.0f).toFloat();
	return std::clamp(v, 0.0f, 1.0f);
}

void Settings::SetEnhanceHighlightRolloff(float rolloff)
{
	const float v = std::clamp(rolloff, 0.0f, 1.0f);
	settings.setValue("settings/enhanceHighlightRolloff", QString::number(v, 'f', 2));
}

float Settings::GetPacketLossReportedMax() const
{
	if (settings.contains("settings/packet_loss_reported_max"))
		return settings.value("settings/packet_loss_reported_max").toFloat();
	if (settings.contains("settings/packet_loss_max"))
		return settings.value("settings/packet_loss_max").toFloat();
	return 0.05f;
}

void Settings::SetPacketLossReportedMax(float reported_max)
{
	settings.setValue("settings/packet_loss_reported_max", QString("%1").arg(reported_max, 0, 'f', 2));
}

static const QMap<WindowType, QString> window_type_values = {
	{ WindowType::SelectedResolution, "Selected Resolution" },
	{ WindowType::CustomResolution, "Custom Resolution"},
	{ WindowType::AdjustableResolution, "Adjust Manually"},
	{ WindowType::Fullscreen, "Fullscreen" },
	{ WindowType::Zoom, "Zoom" },
	{ WindowType::Stretch, "Stretch" }
};

WindowType Settings::GetWindowType() const
{
	auto v = settings.value("settings/window_type", window_type_values[WindowType::Fullscreen]).toString();
	return window_type_values.key(v, WindowType::Fullscreen);
}

void Settings::SetWindowType(WindowType type)
{
	settings.setValue("settings/window_type", window_type_values[type]);
}

uint Settings::GetCustomResolutionWidth() const
{
	return settings.value("settings/custom_resolution_width", 1920).toUInt();
}

void Settings::SetCustomResolutionWidth(uint width)
{
	settings.setValue("settings/custom_resolution_width", width);
}

uint Settings::GetCustomResolutionHeight() const
{
	return settings.value("settings/custom_resolution_length", 1080).toUInt();
}

void Settings::SetCustomResolutionHeight(uint length)
{
	settings.setValue("settings/custom_resolution_length", length);
}

RegisteredHost Settings::GetAutoConnectHost() const
{
	const QByteArray mac = settings.value("settings/auto_connect_mac").toByteArray();
	return GetRegisteredHost(mac.size() == 6 ? HostMAC((const uint8_t *)mac.constData()) : HostMAC());
}

void Settings::SetAutoConnectHost(const QByteArray &mac)
{
	settings.setValue("settings/auto_connect_mac", mac);
}

QString Settings::GetHardwareDecoder() const
{
	return settings.value("settings/hw_decoder", "auto").toString();
}

void Settings::SetHardwareDecoder(const QString &hw_decoder)
{
	settings.setValue("settings/hw_decoder", hw_decoder);
}

int Settings::GetAudioVolume() const
{
	return settings.value("settings/audio_volume", SDL_MIX_MAXVOLUME).toInt();
}

void Settings::SetAudioVolume(int volume)
{
	settings.setValue("settings/audio_volume", volume);
}

int Settings::GetMicVolume() const
{
	return std::clamp(settings.value("settings/mic_volume", SDL_MIX_MAXVOLUME).toInt(), 0, SDL_MIX_MAXVOLUME);
}

void Settings::SetMicVolume(int volume)
{
	settings.setValue("settings/mic_volume", std::clamp(volume, 0, SDL_MIX_MAXVOLUME));
}

unsigned int Settings::GetAudioBufferSize() const
{
	unsigned int v = GetAudioBufferSizeRaw();
	return v ? v : GetAudioBufferSizeDefault();
}

QString Settings::GetAudioOutDevice() const
{
	return settings.value("settings/audio_out_device").toString();
}

QString Settings::GetAudioInDevice() const
{
	return settings.value("settings/audio_in_device").toString();
}

void Settings::SetAudioOutDevice(QString device_name)
{
	settings.setValue("settings/audio_out_device", device_name);
}

void Settings::SetAudioInDevice(QString device_name)
{
	settings.setValue("settings/audio_in_device", device_name);
}

void Settings::SetAudioBufferSize(unsigned int size)
{
	settings.setValue("settings/audio_buffer_size", size);
}

unsigned int Settings::GetWifiDroppedNotif() const
{
	return settings.value("settings/wifi_dropped_notif_percent", 3).toUInt();
}

void Settings::SetWifiDroppedNotif(unsigned int percent)
{
	settings.setValue("settings/wifi_dropped_notif_percent", percent);
}

bool Settings::GetSkipUpnp() const
{
	return settings.value("settings/skip_upnp", true).toBool();
}

void Settings::SetSkipUpnp(bool skip)
{
	settings.setValue("settings/skip_upnp", skip);
}

bool Settings::GetPortGuessingEnabled() const
{
	return settings.value("settings/port_guessing_enabled", false).toBool();
}

void Settings::SetPortGuessingEnabled(bool enabled)
{
	settings.setValue("settings/port_guessing_enabled", enabled);
}

int Settings::GetPortGuessCount() const
{
	return settings.value("settings/port_guessing_count", PORT_GUESS_COUNT_DEFAULT).toInt();
}

void Settings::SetPortGuessCount(int count)
{
	if(count < 0)
		count = 0;
	settings.setValue("settings/port_guessing_count", count);
}

int Settings::GetPortGuessSocketCount() const
{
	return settings.value("settings/port_guessing_socket_count", PORT_GUESS_SOCKS_DEFAULT).toInt();
}

void Settings::SetPortGuessSocketCount(int count)
{
	if(count < 0)
		count = 0;
	settings.setValue("settings/port_guessing_socket_count", count);
}

#if CHIAKI_GUI_ENABLE_SPEEX

bool Settings::GetSpeechProcessingEnabled() const
{
	return settings.value("settings/enable_speech_processing", false).toBool();
}

int Settings::GetNoiseSuppressLevel() const
{
	return settings.value("settings/noise_suppress_level", 6).toInt();
}

int Settings::GetEchoSuppressLevel() const
{
	return settings.value("settings/echo_suppress_level", 30).toInt();
}

void Settings::SetSpeechProcessingEnabled(bool enabled)
{
	settings.setValue("settings/enable_speech_processing", enabled);
}

void Settings::SetNoiseSuppressLevel(int reduceby)
{
	settings.setValue("settings/noise_suppress_level", reduceby);
}

void Settings::SetEchoSuppressLevel(int reduceby)
{
	settings.setValue("settings/echo_suppress_level", reduceby);
}
#endif

QString Settings::GetPsnAuthToken() const
{
	return settings.value("settings/psn_auth_token").toString();
}

void Settings::SetPsnAuthToken(QString auth_token)
{
	settings.setValue("settings/psn_auth_token", auth_token);
}

QString Settings::GetPsnRefreshToken() const
{
	return settings.value("settings/psn_refresh_token").toString();
}

void Settings::SetPsnRefreshToken(QString refresh_token)
{
	settings.setValue("settings/psn_refresh_token", refresh_token);
}

QString Settings::GetPsnAuthTokenExpiry() const
{
	return settings.value("settings/psn_auth_token_expiry").toString();
}

void Settings::SetPsnAuthTokenExpiry(QString expiry_date)
{
	settings.setValue("settings/psn_auth_token_expiry", expiry_date);
}

QString Settings::GetCurrentProfile() const
{
	return default_settings.value("settings/current_profile").toString();
}

void Settings::SetCurrentProfile(QString profile)
{
	if(!profile.isEmpty() && !profiles.contains(profile))
	{
		profiles.append(profile);
		SaveProfiles();
		emit ProfilesUpdated();
	}
	default_settings.setValue("settings/current_profile", profile);
	emit CurrentProfileChanged();
}

bool Settings::GetKeyboardEnabled() const
{
	return settings.value("settings/keyboard_enabled", true).toBool();
}
void Settings::SetKeyboardEnabled(bool enabled)
{
	settings.setValue("settings/keyboard_enabled", enabled);
}

bool Settings::GetMouseTouchEnabled() const
{
	return settings.value("settings/mouse_touch_enabled", true).toBool();
}
void Settings::SetMouseTouchEnabled(bool enabled)
{
	settings.setValue("settings/mouse_touch_enabled", enabled);
}


bool Settings::GetMouseToStickEnabled() const
{
	return settings.value("settings/mouse_to_stick_enabled", false).toBool();
}

void Settings::SetMouseToStickEnabled(bool enabled)
{
	settings.setValue("settings/mouse_to_stick_enabled", enabled);
}

float Settings::GetMouseToStickSensitivity() const
{
	const float value = settings.value("settings/mouse_to_stick_sensitivity", 1.0).toFloat();
	return std::clamp(value, 0.1f, 5.0f);
}

void Settings::SetMouseToStickSensitivity(float sensitivity)
{
	settings.setValue("settings/mouse_to_stick_sensitivity", std::clamp(sensitivity, 0.1f, 5.0f));
}

float Settings::GetMouseToStickDeadzone() const
{
	const float value = settings.value("settings/mouse_to_stick_deadzone", 0.12).toFloat();
	return std::clamp(value, 0.0f, 0.40f);
}

void Settings::SetMouseToStickDeadzone(float deadzone)
{
	settings.setValue("settings/mouse_to_stick_deadzone", std::clamp(deadzone, 0.0f, 0.40f));
}

float Settings::GetMouseToStickSmoothing() const
{
	const float value = settings.value("settings/mouse_to_stick_smoothing", 0.20).toFloat();
	return std::clamp(value, 0.0f, 0.80f);
}

void Settings::SetMouseToStickSmoothing(float smoothing)
{
	settings.setValue("settings/mouse_to_stick_smoothing", std::clamp(smoothing, 0.0f, 0.80f));
}

float Settings::GetMouseToStickYScale() const
{
	const float value = settings.value("settings/mouse_to_stick_y_scale", 1.0).toFloat();
	return std::clamp(value, 0.40f, 1.80f);
}

void Settings::SetMouseToStickYScale(float scale)
{
	settings.setValue("settings/mouse_to_stick_y_scale", std::clamp(scale, 0.40f, 1.80f));
}

float Settings::GetMouseToStickAdsScale() const
{
	const float value = settings.value("settings/mouse_to_stick_ads_scale", 0.85).toFloat();
	return std::clamp(value, 0.30f, 1.50f);
}

void Settings::SetMouseToStickAdsScale(float scale)
{
	settings.setValue("settings/mouse_to_stick_ads_scale", std::clamp(scale, 0.30f, 1.50f));
}

float Settings::GetMouseToStickCurve() const
{
	const float value = settings.value("settings/mouse_to_stick_curve", 0.65).toFloat();
	return std::clamp(value, 0.30f, 1.50f);
}

void Settings::SetMouseToStickCurve(float curve)
{
	settings.setValue("settings/mouse_to_stick_curve", std::clamp(curve, 0.30f, 1.50f));
}

bool Settings::GetMouseToStickInvertY() const
{
	return settings.value("settings/mouse_to_stick_invert_y", false).toBool();
}

void Settings::SetMouseToStickInvertY(bool invert)
{
	settings.setValue("settings/mouse_to_stick_invert_y", invert);
}

bool Settings::GetMouseToStickShowDebug() const
{
	return settings.value("settings/mouse_to_stick_show_debug", false).toBool();
}

void Settings::SetMouseToStickShowDebug(bool show)
{
	settings.setValue("settings/mouse_to_stick_show_debug", show);
}

static bool isValidMouseSideButtonAction(MouseSideButtonAction action)
{
	const int value = static_cast<int>(action);
	return value >= static_cast<int>(MouseSideButtonAction::None) &&
	       value < static_cast<int>(MouseSideButtonAction::Count);
}

MouseSideButtonAction Settings::GetMouseToStickForwardAction() const
{
	const MouseSideButtonAction default_action = MouseSideButtonAction::R3;
	const auto action = static_cast<MouseSideButtonAction>(
		settings.value("settings/mouse_to_stick_forward_action", static_cast<int>(default_action)).toInt());
	return isValidMouseSideButtonAction(action) ? action : default_action;
}

void Settings::SetMouseToStickForwardAction(MouseSideButtonAction action)
{
	if(!isValidMouseSideButtonAction(action))
		action = MouseSideButtonAction::R3;
	settings.setValue("settings/mouse_to_stick_forward_action", static_cast<int>(action));
}

MouseSideButtonAction Settings::GetMouseToStickBackAction() const
{
	const MouseSideButtonAction default_action = MouseSideButtonAction::Circle;
	const auto action = static_cast<MouseSideButtonAction>(
		settings.value("settings/mouse_to_stick_back_action", static_cast<int>(default_action)).toInt());
	return isValidMouseSideButtonAction(action) ? action : default_action;
}

void Settings::SetMouseToStickBackAction(MouseSideButtonAction action)
{
	if(!isValidMouseSideButtonAction(action))
		action = MouseSideButtonAction::Circle;
	settings.setValue("settings/mouse_to_stick_back_action", static_cast<int>(action));
}

bool Settings::GetDpadTouchEnabled() const
{
	return settings.value("settings/dpad_touch_enabled", true).toBool();
}

void Settings::SetDpadTouchEnabled(bool enabled)
{
	settings.setValue("settings/dpad_touch_enabled", enabled);
}

uint16_t Settings::GetDpadTouchIncrement() const
{
	return settings.value("settings/dpad_touch_increment", 30).toUInt();
}

void Settings::SetDpadTouchIncrement(uint16_t increment)
{
	settings.setValue("settings/dpad_touch_increment", increment);
}

uint Settings::GetDpadTouchShortcut1() const {
	return settings.value("settings/dpad_touch_shortcut1", 9).toUInt();
}
void Settings::SetDpadTouchShortcut1(uint button) {
	settings.setValue("settings/dpad_touch_shortcut1", button);
}

uint Settings::GetDpadTouchShortcut2() const {
	return settings.value("settings/dpad_touch_shortcut2", 10).toUInt();
}
void Settings::SetDpadTouchShortcut2(uint button) {
	settings.setValue("settings/dpad_touch_shortcut2", button);
}

uint Settings::GetDpadTouchShortcut3() const {
	return settings.value("settings/dpad_touch_shortcut3", 7).toUInt();
}
void Settings::SetDpadTouchShortcut3(uint button) {
	settings.setValue("settings/dpad_touch_shortcut3", button);
}

uint Settings::GetDpadTouchShortcut4() const {
	return settings.value("settings/dpad_touch_shortcut4", 0).toUInt();
}
void Settings::SetDpadTouchShortcut4(uint button) {
	settings.setValue("settings/dpad_touch_shortcut4", button);
}

bool Settings::GetStreamMenuEnabled() const
{
	return settings.value("settings/stream_menu_enabled", true).toBool();
}

void Settings::SetStreamMenuEnabled(bool enabled)
{
	settings.setValue("settings/stream_menu_enabled", enabled);
}

uint Settings::GetStreamMenuShortcut1() const {
	return settings.value("settings/stream_menu_shortcut1", 9).toUInt();
}
void Settings::SetStreamMenuShortcut1(uint button) {
	settings.setValue("settings/stream_menu_shortcut1", button);
}

uint Settings::GetStreamMenuShortcut2() const {
	return settings.value("settings/stream_menu_shortcut2", 10).toUInt();
}
void Settings::SetStreamMenuShortcut2(uint button) {
	settings.setValue("settings/stream_menu_shortcut2", button);
}

uint Settings::GetStreamMenuShortcut3() const {
	return settings.value("settings/stream_menu_shortcut3", 11).toUInt();
}
void Settings::SetStreamMenuShortcut3(uint button) {
	settings.setValue("settings/stream_menu_shortcut3", button);
}

uint Settings::GetStreamMenuShortcut4() const {
	return settings.value("settings/stream_menu_shortcut4", 12).toUInt();
}
void Settings::SetStreamMenuShortcut4(uint button) {
	settings.setValue("settings/stream_menu_shortcut4", button);
}

static QList<uint> defaultCropShortcutCombo()
{
	return { 9, 10, 8, 0 }; // L1 + R1 + D-Pad Down
}

static int cropShortcutButtonFromName(const QString &name)
{
	const QString key = name.trimmed().toLower();
	if(key.isEmpty() || key == QStringLiteral("not used") || key == QStringLiteral("none"))
		return 0;
	if(key == QStringLiteral("cross")) return 1;
	if(key == QStringLiteral("moon")) return 2;
	if(key == QStringLiteral("box")) return 3;
	if(key == QStringLiteral("pyramid")) return 4;
	if(key == QStringLiteral("dpad left") || key == QStringLiteral("d-pad left")) return 5;
	if(key == QStringLiteral("dpad right") || key == QStringLiteral("d-pad right")) return 6;
	if(key == QStringLiteral("dpad up") || key == QStringLiteral("d-pad up")) return 7;
	if(key == QStringLiteral("dpad down") || key == QStringLiteral("d-pad down")) return 8;
	if(key == QStringLiteral("l1")) return 9;
	if(key == QStringLiteral("r1")) return 10;
	if(key == QStringLiteral("l3")) return 11;
	if(key == QStringLiteral("r3")) return 12;
	if(key == QStringLiteral("options")) return 13;
	if(key == QStringLiteral("share")) return 14;
	if(key == QStringLiteral("touchpad")) return 15;
	if(key == QStringLiteral("ps")) return 16;
	return -1;
}

static QList<uint> parseCropShortcutCombo(const QString &raw)
{
	const QString trimmed = raw.trimmed();
	if(trimmed.isEmpty())
		return defaultCropShortcutCombo();
	QStringList parts = trimmed.contains(QLatin1Char('+'))
		? trimmed.split(QLatin1Char('+'), Qt::SkipEmptyParts)
		: trimmed.split(QLatin1Char(','), Qt::KeepEmptyParts);
	if(parts.size() > 4)
		return defaultCropShortcutCombo();
	QList<uint> combo;
	combo.reserve(4);
	for(const QString &part : parts)
	{
		const QString token = part.trimmed();
		bool ok = false;
		const int numeric = token.toInt(&ok);
		int button = -1;
		if(ok)
		{
			if(numeric >= 0 && numeric <= 16)
				button = numeric;
		}
		else
			button = cropShortcutButtonFromName(token);
		if(button < 0)
			return defaultCropShortcutCombo();
		combo.append(static_cast<uint>(button));
	}
	while(combo.size() < 4)
		combo.append(0);
	return combo;
}

QList<uint> Settings::GetCropShortcutCombo() const
{
	return parseCropShortcutCombo(settings.value("settings/crop_shortcut_combo", QStringLiteral("9,10,8,0")).toString());
}

void Settings::SetCropShortcutCombo(const QList<uint> &combo)
{
	QList<uint> normalized = combo.size() == 4 ? combo : defaultCropShortcutCombo();
	for(uint &button : normalized)
	{
		if(button > 16)
			button = 0;
	}
	settings.setValue("settings/crop_shortcut_combo",
			QStringLiteral("%1,%2,%3,%4")
				.arg(normalized.at(0))
				.arg(normalized.at(1))
				.arg(normalized.at(2))
				.arg(normalized.at(3)));
}

bool Settings::GetCropShortcutEnabled() const
{
	return settings.value("settings/crop_shortcut_enabled", true).toBool();
}

void Settings::SetCropShortcutEnabled(bool enabled)
{
	settings.setValue("settings/crop_shortcut_enabled", enabled);
}

uint Settings::GetCropShortcut1() const {
	return GetCropShortcutCombo().value(0, 0);
}
void Settings::SetCropShortcut1(uint button) {
	QList<uint> combo = GetCropShortcutCombo();
	combo[0] = button;
	SetCropShortcutCombo(combo);
}

uint Settings::GetCropShortcut2() const {
	return GetCropShortcutCombo().value(1, 0);
}
void Settings::SetCropShortcut2(uint button) {
	QList<uint> combo = GetCropShortcutCombo();
	combo[1] = button;
	SetCropShortcutCombo(combo);
}

uint Settings::GetCropShortcut3() const {
	return GetCropShortcutCombo().value(2, 0);
}
void Settings::SetCropShortcut3(uint button) {
	QList<uint> combo = GetCropShortcutCombo();
	combo[2] = button;
	SetCropShortcutCombo(combo);
}

uint Settings::GetCropShortcut4() const {
	return GetCropShortcutCombo().value(3, 0);
}
void Settings::SetCropShortcut4(uint button) {
	QList<uint> combo = GetCropShortcutCombo();
	combo[3] = button;
	SetCropShortcutCombo(combo);
}

QString Settings::GetPsnAccountId() const
{
	return settings.value("settings/psn_account_id").toString();
}

void Settings::SetPsnAccountId(QString account_id)
{
	settings.setValue("settings/psn_account_id", account_id);
}

ChiakiConnectVideoProfile Settings::GetVideoProfileLocalPS4()
{
	ChiakiConnectVideoProfile profile = {};
	chiaki_connect_video_profile_preset(&profile, GetResolutionLocalPS4(), GetFPSLocalPS4());
	unsigned int bitrate = GetBitrateLocalPS4();
	if(bitrate)
		profile.bitrate = bitrate;
	profile.codec = GetCodecPS4();
	return profile;
}

ChiakiConnectVideoProfile Settings::GetVideoProfileRemotePS4()
{
	ChiakiConnectVideoProfile profile = {};
	chiaki_connect_video_profile_preset(&profile, GetResolutionRemotePS4(), GetFPSRemotePS4());
	unsigned int bitrate = GetBitrateRemotePS4();
	if(bitrate)
		profile.bitrate = bitrate;
	profile.codec = GetCodecPS4();
	return profile;
}

ChiakiConnectVideoProfile Settings::GetVideoProfileLocalPS5()
{
	ChiakiConnectVideoProfile profile = {};
	chiaki_connect_video_profile_preset(&profile, GetResolutionLocalPS5(), GetFPSLocalPS5());
	unsigned int bitrate = GetBitrateLocalPS5();
	if(bitrate)
		profile.bitrate = bitrate;
	profile.codec = GetCodecLocalPS5();
	return profile;
}

ChiakiConnectVideoProfile Settings::GetVideoProfileRemotePS5()
{
	ChiakiConnectVideoProfile profile = {};
	chiaki_connect_video_profile_preset(&profile, GetResolutionRemotePS5(), GetFPSRemotePS5());
	unsigned int bitrate = GetBitrateRemotePS5();
	if(bitrate)
		profile.bitrate = bitrate;
	profile.codec = GetCodecRemotePS5();
	return profile;
}

static const QMap<DisconnectAction, QString> disconnect_action_values = {
	{ DisconnectAction::Ask, "ask" },
	{ DisconnectAction::AlwaysNothing, "nothing" },
	{ DisconnectAction::AlwaysSleep, "sleep" }
};

static const DisconnectAction disconnect_action_default = DisconnectAction::Ask;

DisconnectAction Settings::GetDisconnectAction()
{
	auto v = settings.value("settings/disconnect_action", disconnect_action_values[disconnect_action_default]).toString();
	return disconnect_action_values.key(v, disconnect_action_default);
}

void Settings::SetDisconnectAction(DisconnectAction action)
{
	settings.setValue("settings/disconnect_action", disconnect_action_values[action]);
}

static const QMap<SuspendAction, QString> suspend_action_values = {
	{ SuspendAction::Sleep, "sleep" },
	{ SuspendAction::Nothing, "nothing" },
};

static const SuspendAction suspend_action_default = SuspendAction::Nothing;

SuspendAction Settings::GetSuspendAction()
{
	auto v = settings.value("settings/suspend_action", suspend_action_values[suspend_action_default]).toString();
	return suspend_action_values.key(v, suspend_action_default);
}

void Settings::SetSuspendAction(SuspendAction action)
{
	settings.setValue("settings/suspend_action", suspend_action_values[action]);
}

int Settings::GetDisplayTargetContrast() const
{
	return settings.value("settings/display_target_contrast", 0).toInt();
}

void Settings::SetDisplayTargetContrast(int contrast)
{
	settings.setValue("settings/display_target_contrast", contrast);
}

int Settings::GetDisplayTargetPeak() const
{
	return settings.value("settings/display_target_peak", 0).toInt();
}

void Settings::SetDisplayTargetPeak(int peak)
{
	settings.setValue("settings/display_target_peak", peak);
}

int Settings::GetDisplayTargetTrc() const
{
	return settings.value("settings/display_target_trc", 0).toInt();
}

void Settings::SetDisplayTargetTrc(int trc)
{
	settings.setValue("settings/display_target_trc", trc);
}

int Settings::GetDisplayTargetPrim() const
{
	return settings.value("settings/display_target_prim", 0).toInt();
}

void Settings::SetDisplayTargetPrim(int prim)
{
	settings.setValue("settings/display_target_prim", prim);
}


static const QMap<PlaceboUpscaler, QString> placebo_upscaler_values = {
	{ PlaceboUpscaler::None, "none" },
	{ PlaceboUpscaler::Nearest, "nearest" },
	{ PlaceboUpscaler::Bilinear, "bilinear" },
	{ PlaceboUpscaler::Oversample, "oversample" },
	{ PlaceboUpscaler::Bicubic, "bicubic" },
	{ PlaceboUpscaler::Gaussian, "gaussian" },
	{ PlaceboUpscaler::CatmullRom, "catmull_rom" },
	{ PlaceboUpscaler::Lanczos, "lanczos" },
	{ PlaceboUpscaler::EwaLanczos, "ewa_lanczos" },
	{ PlaceboUpscaler::EwaLanczosSharp, "ewa_lanczossharp" },
	{ PlaceboUpscaler::EwaLanczos4Sharpest, "ewa_lanczos4sharpest" },
	{ PlaceboUpscaler::FSR, "fsr" },
	{ PlaceboUpscaler::FSRCNNX8, "fsrcnnx_x2_8_0_4_1" },
	{ PlaceboUpscaler::FSRCNNX16, "fsrcnnx_x2_16_0_4_1" },
};

static const PlaceboUpscaler placebo_upscaler_default = PlaceboUpscaler::EwaLanczosSharp;

PlaceboUpscaler Settings::GetPlaceboUpscaler() const
{
	auto v = placebo_settings.value("placebo_settings/upscaler", placebo_upscaler_values[placebo_upscaler_default]).toString();
	return placebo_upscaler_values.key(v, placebo_upscaler_default);
}

void Settings::SetPlaceboUpscaler(PlaceboUpscaler upscaler)
{
	placebo_settings.setValue("placebo_settings/upscaler", placebo_upscaler_values[upscaler]);
}

static const PlaceboUpscaler placebo_plane_upscaler_default = PlaceboUpscaler::None;

PlaceboUpscaler Settings::GetPlaceboPlaneUpscaler() const
{
	auto v = placebo_settings.value("placebo_settings/plane_upscaler", placebo_upscaler_values[placebo_plane_upscaler_default]).toString();
	return placebo_upscaler_values.key(v, placebo_plane_upscaler_default);
}

void Settings::SetPlaceboPlaneUpscaler(PlaceboUpscaler upscaler)
{
	placebo_settings.setValue("placebo_settings/plane_upscaler", placebo_upscaler_values[upscaler]);
}

static const QMap<PlaceboDownscaler, QString> placebo_downscaler_values = {
	{ PlaceboDownscaler::None, "none" },
	{ PlaceboDownscaler::Box, "box" },
	{ PlaceboDownscaler::Hermite, "hermite" },
	{ PlaceboDownscaler::Bilinear, "bilinear" },
	{ PlaceboDownscaler::Bicubic, "bicubic" },
	{ PlaceboDownscaler::Gaussian, "gaussian" },
	{ PlaceboDownscaler::CatmullRom, "catmull_rom" },
	{ PlaceboDownscaler::Mitchell, "mitchell" },
	{ PlaceboDownscaler::Lanczos, "lanczos" },
};

static const PlaceboDownscaler placebo_downscaler_default = PlaceboDownscaler::Hermite;

PlaceboDownscaler Settings::GetPlaceboDownscaler() const
{
	auto v = placebo_settings.value("placebo_settings/downscaler", placebo_downscaler_values[placebo_downscaler_default]).toString();
	return placebo_downscaler_values.key(v, placebo_downscaler_default);
}

void Settings::SetPlaceboDownscaler(PlaceboDownscaler downscaler)
{
	placebo_settings.setValue("placebo_settings/downscaler", placebo_downscaler_values[downscaler]);
}

static const PlaceboDownscaler placebo_plane_downscaler_default = PlaceboDownscaler::None;

PlaceboDownscaler Settings::GetPlaceboPlaneDownscaler() const
{
	auto v = placebo_settings.value("placebo_settings/plane_downscaler", placebo_downscaler_values[placebo_plane_downscaler_default]).toString();
	return placebo_downscaler_values.key(v, placebo_plane_downscaler_default);
}

void Settings::SetPlaceboPlaneDownscaler(PlaceboDownscaler downscaler)
{
	placebo_settings.setValue("placebo_settings/plane_downscaler", placebo_downscaler_values[downscaler]);
}

PlaceboFrameMixer Settings::GetPlaceboFrameMixer() const
{
	auto v = settings.value(frame_mixer_key, placebo_frame_mixer_values[placebo_frame_mixer_default]).toString().toLower();
	return placebo_frame_mixer_lookup.value(v, placebo_frame_mixer_default);
}

void Settings::SetPlaceboFrameMixer(PlaceboFrameMixer frame_mixer)
{
	settings.setValue(frame_mixer_key, placebo_frame_mixer_values[frame_mixer]);
}

bool Settings::GetPlaceboDeinterlaceEnabled() const
{
	QString value = placebo_settings.value("placebo_settings/deinterlace", "no").toString().toLower();
	return value == "yes";
}

void Settings::SetPlaceboDeinterlaceEnabled(bool enabled)
{
	placebo_settings.setValue("placebo_settings/deinterlace", enabled ? "yes" : "no");
}

PlaceboDeinterlacePreset Settings::GetPlaceboDeinterlacePreset() const
{
	auto v = placebo_settings.value("placebo_settings/deinterlace_preset", placebo_deinterlace_preset_values[placebo_deinterlace_preset_default]).toString();
	return placebo_deinterlace_preset_lookup.value(v, placebo_deinterlace_preset_default);
}

void Settings::SetPlaceboDeinterlacePreset(PlaceboDeinterlacePreset preset)
{
	placebo_settings.setValue("placebo_settings/deinterlace_preset", placebo_deinterlace_preset_values[preset]);
}

PlaceboDeinterlaceAlgorithm Settings::GetPlaceboDeinterlaceAlgorithm() const
{
	auto v = placebo_settings.value("placebo_settings/deinterlace_algo", placebo_deinterlace_algo_values[placebo_deinterlace_algo_default]).toString();
	return placebo_deinterlace_algo_lookup.value(v, placebo_deinterlace_algo_default);
}

void Settings::SetPlaceboDeinterlaceAlgorithm(PlaceboDeinterlaceAlgorithm algorithm)
{
	placebo_settings.setValue("placebo_settings/deinterlace_algo", placebo_deinterlace_algo_values[algorithm]);
}

bool Settings::GetPlaceboDeinterlaceSkipSpatial() const
{
	QString value = placebo_settings.value("placebo_settings/deinterlace_skip_spatial", "no").toString().toLower();
	return value == "yes";
}

void Settings::SetPlaceboDeinterlaceSkipSpatial(bool skip)
{
	placebo_settings.setValue("placebo_settings/deinterlace_skip_spatial", skip ? "yes" : "no");
}

QString Settings::GetPlaceboDeinterlacePresetValue() const
{
	return placebo_settings.value("placebo_settings/deinterlace_preset", placebo_deinterlace_preset_values[placebo_deinterlace_preset_default]).toString();
}

QString Settings::GetPlaceboDeinterlaceAlgorithmValue() const
{
	return placebo_settings.value("placebo_settings/deinterlace_algo", placebo_deinterlace_algo_values[placebo_deinterlace_algo_default]).toString();
}

float Settings::GetPlaceboAntiringingStrength() const
{
	return placebo_settings.value("placebo_settings/antiringing_strength", 0.0).toFloat();
}

void Settings::SetPlaceboAntiringingStrength(float strength)
{
	placebo_settings.setValue("placebo_settings/antiringing_strength", QString("%1").arg(strength, 0, 'f', 2));
}

bool Settings::GetPlaceboDebandEnabled() const
{
	QString value = placebo_settings.value("placebo_settings/deband", "yes").toString();
	bool enabled;
	if(value == "yes")
		enabled = true;
	else
		enabled = false;
	return enabled;
}

void Settings::SetPlaceboDebandEnabled(bool enabled)
{
	placebo_settings.setValue("placebo_settings/deband", enabled ? "yes" : "no");
}

static const QMap<PlaceboDebandPreset, QString> placebo_deband_preset_values = {
	{ PlaceboDebandPreset::None, "" },
	{ PlaceboDebandPreset::Default, "default" },
};

static const PlaceboDebandPreset placebo_deband_preset_default = PlaceboDebandPreset::None;

PlaceboDebandPreset Settings::GetPlaceboDebandPreset() const
{
	auto v = placebo_settings.value("placebo_settings/deband_preset", placebo_deband_preset_values[placebo_deband_preset_default]).toString();
	return placebo_deband_preset_values.key(v, placebo_deband_preset_default);
}

void Settings::SetPlaceboDebandPreset(PlaceboDebandPreset preset)
{
	if(placebo_deband_preset_values[preset].isEmpty())
		placebo_settings.remove("placebo_settings/deband_preset");
	else
		placebo_settings.setValue("placebo_settings/deband_preset", placebo_deband_preset_values[preset]);
}

int Settings::GetPlaceboDebandIterations() const
{
	return placebo_settings.value("placebo_settings/deband_iterations", 1).toInt();
}

void Settings::SetPlaceboDebandIterations(int iterations)
{
	placebo_settings.setValue("placebo_settings/deband_iterations", iterations);
}

float Settings::GetPlaceboDebandThreshold() const
{
	return placebo_settings.value("placebo_settings/deband_threshold", 3.0).toFloat();
}

void Settings::SetPlaceboDebandThreshold(float threshold)
{
	placebo_settings.setValue("placebo_settings/deband_threshold",QString("%1").arg(threshold, 0, 'f', 1));
}

float Settings::GetPlaceboDebandRadius() const
{
	return placebo_settings.value("placebo_settings/deband_radius", 16.0).toFloat();
}

void Settings::SetPlaceboDebandRadius(float radius)
{
	placebo_settings.setValue("placebo_settings/deband_radius", QString("%1").arg(radius, 0, 'f', 1));
}

float Settings::GetPlaceboDebandGrain() const
{
	return placebo_settings.value("placebo_settings/deband_grain", 4.0).toFloat();
}

void Settings::SetPlaceboDebandGrain(float grain)
{
	placebo_settings.setValue("placebo_settings/deband_grain", QString("%1").arg(grain, 0, 'f', 1));
}

bool Settings::GetPlaceboSigmoidEnabled() const
{
	QString value = placebo_settings.value("placebo_settings/sigmoid", "yes").toString();
	bool enabled;
	if(value == "yes")
		enabled = true;
	else
		enabled = false;
	return enabled;
}

void Settings::SetPlaceboSigmoidEnabled(bool enabled)
{
	if(enabled)
		placebo_settings.setValue("placebo_settings/sigmoid", "yes");
	else
		placebo_settings.setValue("placebo_settings/sigmoid", "no");
}

static const QMap<PlaceboSigmoidPreset, QString> placebo_sigmoid_preset_values = {
	{ PlaceboSigmoidPreset::None, "" },
	{ PlaceboSigmoidPreset::Default, "default" },
};

static const PlaceboSigmoidPreset placebo_sigmoid_preset_default = PlaceboSigmoidPreset::None;

PlaceboSigmoidPreset Settings::GetPlaceboSigmoidPreset() const
{
	auto v = placebo_settings.value("placebo_settings/sigmoid_preset", placebo_sigmoid_preset_values[placebo_sigmoid_preset_default]).toString();
	return placebo_sigmoid_preset_values.key(v, placebo_sigmoid_preset_default);
}

void Settings::SetPlaceboSigmoidPreset(PlaceboSigmoidPreset preset)
{
	if(placebo_sigmoid_preset_values[preset].isEmpty())
		placebo_settings.remove("placebo_settings/sigmoid_preset");
	else
		placebo_settings.setValue("placebo_settings/sigmoid_preset", placebo_sigmoid_preset_values[preset]);
}

float Settings::GetPlaceboSigmoidCenter() const
{
	return placebo_settings.value("placebo_settings/sigmoid_center", 0.75).toFloat();
}

void Settings::SetPlaceboSigmoidCenter(float center)
{
	placebo_settings.setValue("placebo_settings/sigmoid_center", QString("%1").arg(center, 0, 'f', 2));
}

float Settings::GetPlaceboSigmoidSlope() const
{
	return placebo_settings.value("placebo_settings/sigmoid_slope", 6.5).toFloat();
}

void Settings::SetPlaceboSigmoidSlope(float slope)
{
	placebo_settings.setValue("placebo_settings/sigmoid_slope", QString("%1").arg(slope, 0, 'f', 1));
}

bool Settings::GetPlaceboColorAdjustmentEnabled() const
{
	QString value = placebo_settings.value("placebo_settings/color_adjustment", "yes").toString();
	bool enabled;
	if(value == "yes")
		enabled = true;
	else
		enabled = false;
	return enabled;
}

void Settings::SetPlaceboColorAdjustmentEnabled(bool enabled)
{
	if(enabled)
		placebo_settings.setValue("placebo_settings/color_adjustment", "yes");
	else
		placebo_settings.setValue("placebo_settings/color_adjustment", "no");
}

static const QMap<PlaceboColorAdjustmentPreset, QString> placebo_color_adjustment_preset_values = {
	{ PlaceboColorAdjustmentPreset::None, "" },
	{ PlaceboColorAdjustmentPreset::Neutral, "neutral" },
};

static const PlaceboColorAdjustmentPreset placebo_color_adjustment_preset_default = PlaceboColorAdjustmentPreset::None;

PlaceboColorAdjustmentPreset Settings::GetPlaceboColorAdjustmentPreset() const
{
	auto v = placebo_settings.value("placebo_settings/color_adjustment_preset", placebo_color_adjustment_preset_values[placebo_color_adjustment_preset_default]).toString();
	return placebo_color_adjustment_preset_values.key(v, placebo_color_adjustment_preset_default);
}

void Settings::SetPlaceboColorAdjustmentPreset(PlaceboColorAdjustmentPreset preset)
{
	if(placebo_color_adjustment_preset_values[preset].isEmpty())
		placebo_settings.remove("placebo_settings/color_adjustment_preset");
	else
		placebo_settings.setValue("placebo_settings/color_adjustment_preset", placebo_color_adjustment_preset_values[preset]);
}

float Settings::GetPlaceboColorAdjustmentBrightness() const
{
	return placebo_settings.value("placebo_settings/brightness", 0.0).toFloat();
}

void Settings::SetPlaceboColorAdjustmentBrightness(float brightness)
{
	placebo_settings.setValue("placebo_settings/brightness", QString("%1").arg(brightness, 0, 'f', 2));
}

float Settings::GetPlaceboColorAdjustmentContrast() const
{
	return placebo_settings.value("placebo_settings/contrast", 1.0).toFloat();
}

void Settings::SetPlaceboColorAdjustmentContrast(float contrast)
{
	placebo_settings.setValue("placebo_settings/contrast", QString("%1").arg(contrast, 0, 'f', 1));
}

float Settings::GetPlaceboColorAdjustmentSaturation() const
{
	return placebo_settings.value("placebo_settings/saturation", 1.0).toFloat();
}

void Settings::SetPlaceboColorAdjustmentSaturation(float saturation)
{
	placebo_settings.setValue("placebo_settings/saturation", QString("%1").arg(saturation, 0, 'f', 2));
}

float Settings::GetPlaceboColorAdjustmentHue() const
{
	return placebo_settings.value("placebo_settings/hue", 0.0).toFloat();
}

void Settings::SetPlaceboColorAdjustmentHue(float hue)
{
	placebo_settings.setValue("placebo_settings/hue", QString("%1").arg(hue, 0, 'f', 2));
}

float Settings::GetPlaceboColorAdjustmentGamma() const
{
	return placebo_settings.value("placebo_settings/gamma", 1.0).toFloat();
}

void Settings::SetPlaceboColorAdjustmentGamma(float gamma)
{
	placebo_settings.setValue("placebo_settings/gamma", QString("%1").arg(gamma, 0, 'f', 1));
}

float Settings::GetPlaceboColorAdjustmentTemperature() const
{
	return placebo_settings.value("placebo_settings/temperature", 0.0).toFloat();
}

void Settings::SetPlaceboColorAdjustmentTemperature(float temperature)
{
	placebo_settings.setValue("placebo_settings/temperature", QString("%1").arg(temperature, 0, 'f', 3));
}

bool Settings::GetPlaceboPeakDetectionEnabled() const
{
	QString value = placebo_settings.value("placebo_settings/peak_detect", "yes").toString();
	bool enabled;
	if(value == "yes")
		enabled = true;
	else
		enabled = false;
	return enabled;
}

void Settings::SetPlaceboPeakDetectionEnabled(bool enabled)
{
	if(enabled)
		placebo_settings.setValue("placebo_settings/peak_detect", "yes");
	else
		placebo_settings.setValue("placebo_settings/peak_detect", "no");
}

static const QMap<PlaceboPeakDetectionPreset, QString> placebo_peak_detection_preset_values = {
	{ PlaceboPeakDetectionPreset::None, "" },
	{ PlaceboPeakDetectionPreset::Default, "default" },
	{ PlaceboPeakDetectionPreset::HighQuality, "high_quality" },
};

static const PlaceboPeakDetectionPreset placebo_peak_detection_preset_default = PlaceboPeakDetectionPreset::None;

PlaceboPeakDetectionPreset Settings::GetPlaceboPeakDetectionPreset() const
{
	auto v = placebo_settings.value("placebo_settings/peak_detect_preset", placebo_peak_detection_preset_values[placebo_peak_detection_preset_default]).toString();
	return placebo_peak_detection_preset_values.key(v, placebo_peak_detection_preset_default);
}

void Settings::SetPlaceboPeakDetectionPreset(PlaceboPeakDetectionPreset preset)
{
	if(placebo_peak_detection_preset_values[preset].isEmpty())
		placebo_settings.remove("placebo_settings/peak_detect_preset");
	else
		placebo_settings.setValue("placebo_settings/peak_detect_preset", placebo_peak_detection_preset_values[preset]);
}

float Settings::GetPlaceboPeakDetectionPeakSmoothingPeriod() const
{
	return placebo_settings.value("placebo_settings/peak_smoothing_period", 20.0).toFloat();
}

void Settings::SetPlaceboPeakDetectionPeakSmoothingPeriod(float period)
{
	placebo_settings.setValue("placebo_settings/peak_smoothing_period", QString("%1").arg(period, 0, 'f', 1));
}

float Settings::GetPlaceboPeakDetectionSceneThresholdLow() const
{
	return placebo_settings.value("placebo_settings/scene_threshold_low", 1.0).toFloat();
}

void Settings::SetPlaceboPeakDetectionSceneThresholdLow(float threshold_low)
{
	placebo_settings.setValue("placebo_settings/scene_threshold_low", QString("%1").arg(threshold_low, 0, 'f', 1));
}

float Settings::GetPlaceboPeakDetectionSceneThresholdHigh() const
{
	return placebo_settings.value("placebo_settings/scene_threshold_high", 3.0).toFloat();
}

void Settings::SetPlaceboPeakDetectionSceneThresholdHigh(float threshold_high)
{
	placebo_settings.setValue("placebo_settings/scene_threshold_high", QString("%1").arg(threshold_high, 0, 'f', 1));
}

float Settings::GetPlaceboPeakDetectionPeakPercentile() const
{
	return placebo_settings.value("placebo_settings/peak_percentile", 100.0).toFloat();
}

void Settings::SetPlaceboPeakDetectionPeakPercentile(float peak)
{
	placebo_settings.setValue("placebo_settings/peak_percentile", QString("%1").arg(peak, 0, 'f', 3));
}

float Settings::GetPlaceboPeakDetectionBlackCutoff() const
{
	return placebo_settings.value("placebo_settings/black_cutoff", 1.0).toFloat();
}

void Settings::SetPlaceboPeakDetectionBlackCutoff(float cutoff)
{
	placebo_settings.setValue("placebo_settings/black_cutoff", QString("%1").arg(cutoff, 0, 'f', 1));
}

bool Settings::GetPlaceboPeakDetectionAllowDelayedPeak() const
{
	bool allowed;
	QString value = placebo_settings.value("placebo_settings/allow_delayed_peak", "no").toString();
	if(value == "yes")
		allowed = true;
	else
		allowed = false;
	return allowed;
}

void Settings::SetPlaceboPeakDetectionAllowDelayedPeak(bool allowed)
{
	if(allowed)
		placebo_settings.setValue("placebo_settings/allow_delayed_peak", "yes");
	else
		placebo_settings.setValue("placebo_settings/allow_delayed_peak", "no");
}

bool Settings::GetPlaceboColorMappingEnabled() const
{
	bool enabled;
	QString value = placebo_settings.value("placebo_settings/color_map", "yes").toString();
	if(value == "yes")
		enabled = true;
	else
		enabled = false;
	return enabled;
}

void Settings::SetPlaceboColorMappingEnabled(bool enabled)
{
	if(enabled)
		placebo_settings.setValue("placebo_settings/color_map", "yes");
	else
		placebo_settings.setValue("placebo_settings/color_map", "no");
}

static const QMap<PlaceboColorMappingPreset, QString> placebo_color_mapping_preset_values = {
	{ PlaceboColorMappingPreset::None, "" },
	{ PlaceboColorMappingPreset::Default, "default" },
	{ PlaceboColorMappingPreset::HighQuality, "high_quality" },
};

static const PlaceboColorMappingPreset placebo_color_mapping_default = PlaceboColorMappingPreset::None;

PlaceboColorMappingPreset Settings::GetPlaceboColorMappingPreset() const
{
	auto v = placebo_settings.value("placebo_settings/color_map_preset", placebo_color_mapping_preset_values[placebo_color_mapping_default]).toString();
	return placebo_color_mapping_preset_values.key(v, placebo_color_mapping_default);
}

void Settings::SetPlaceboColorMappingPreset(PlaceboColorMappingPreset preset)
{
	if(placebo_color_mapping_preset_values[preset].isEmpty())
		placebo_settings.remove("placebo_settings/color_map_preset");
	else
		placebo_settings.setValue("placebo_settings/color_map_preset", placebo_color_mapping_preset_values[preset]);
}

static const QMap<PlaceboGamutMappingFunction, QString> placebo_gamut_mapping_function_values = {
	{ PlaceboGamutMappingFunction::Clip, "clip" },
	{ PlaceboGamutMappingFunction::Perceptual, "perceptual" },
	{ PlaceboGamutMappingFunction::SoftClip, "softclip" },
	{ PlaceboGamutMappingFunction::Relative, "relative" },
	{ PlaceboGamutMappingFunction::Saturation, "saturation" },
	{ PlaceboGamutMappingFunction::Absolute, "absolute" },
	{ PlaceboGamutMappingFunction::Desaturate, "desaturate" },
	{ PlaceboGamutMappingFunction::Darken, "darken" },
	{ PlaceboGamutMappingFunction::Highlight, "highlight" },
	{ PlaceboGamutMappingFunction::Linear, "linear" },
};

static const PlaceboGamutMappingFunction placebo_gamut_mapping_function_default = PlaceboGamutMappingFunction::Perceptual;

PlaceboGamutMappingFunction Settings::GetPlaceboGamutMappingFunction() const
{
	auto v = placebo_settings.value("placebo_settings/gamut_mapping", placebo_gamut_mapping_function_values[placebo_gamut_mapping_function_default]).toString();
	return placebo_gamut_mapping_function_values.key(v, placebo_gamut_mapping_function_default);
}

void Settings::SetPlaceboGamutMappingFunction(PlaceboGamutMappingFunction function)
{
	placebo_settings.setValue("placebo_settings/gamut_mapping", placebo_gamut_mapping_function_values[function]);
}

float Settings::GetPlaceboGamutMappingPerceptualDeadzone() const
{
	return placebo_settings.value("placebo_settings/perceptual_deadzone", 0.30).toFloat();
}

void Settings::SetPlaceboGamutMappingPerceptualDeadzone(float deadzone)
{
	placebo_settings.setValue("placebo_settings/perceptual_deadzone", QString("%1").arg(deadzone, 0, 'f', 2));
}

float Settings::GetPlaceboGamutMappingPerceptualStrength() const
{
	return placebo_settings.value("placebo_settings/perceptual_strength", 0.80).toFloat();
}

void Settings::SetPlaceboGamutMappingPerceptualStrength(float strength)
{
	placebo_settings.setValue("placebo_settings/perceptual_strength", QString("%1").arg(strength, 0, 'f', 2));
}

float Settings::GetPlaceboGamutMappingColorimetricGamma() const
{
	return placebo_settings.value("placebo_settings/colorimetric_gamma", 1.80).toFloat();
}

void Settings::SetPlaceboGamutMappingColorimetricGamma(float gamma)
{
	placebo_settings.setValue("placebo_settings/colorimetric_gamma", QString("%1").arg(gamma, 0, 'f', 2));
}

float Settings::GetPlaceboGamutMappingSoftClipKnee() const
{
	return placebo_settings.value("placebo_settings/softclip_knee", 0.70).toFloat();
}

void Settings::SetPlaceboGamutMappingSoftClipKnee(float knee)
{
	placebo_settings.setValue("placebo_settings/softclip_knee", QString("%1").arg(knee, 0, 'f', 2));
}

float Settings::GetPlaceboGamutMappingSoftClipDesat() const
{
	return placebo_settings.value("placebo_settings/softclip_desat", 0.35).toFloat();
}

void Settings::SetPlaceboGamutMappingSoftClipDesat(float strength)
{
	placebo_settings.setValue("placebo_settings/softclip_desat", QString("%1").arg(strength, 0, 'f', 2));
}

int Settings::GetPlaceboGamutMappingLut3dSizeI() const
{
	return placebo_settings.value("placebo_settings/lut3d_size_I", 48).toInt();
}

void Settings::SetPlaceboGamutMappingLut3dSizeI(int size)
{
	placebo_settings.setValue("placebo_settings/lut3d_size_I", size);
}

int Settings::GetPlaceboGamutMappingLut3dSizeC() const
{
	return placebo_settings.value("placebo_settings/lut3d_size_C", 32).toInt();
}

void Settings::SetPlaceboGamutMappingLut3dSizeC(int size)
{
	placebo_settings.setValue("placebo_settings/lut3d_size_C", size);
}

int Settings::GetPlaceboGamutMappingLut3dSizeH() const
{
	return placebo_settings.value("placebo_settings/lut3d_size_h", 256).toInt();
}

void Settings::SetPlaceboGamutMappingLut3dSizeH(int size)
{
	placebo_settings.setValue("placebo_settings/lut3d_size_h", size);
}

bool Settings::GetPlaceboGamutMappingLut3dTricubicEnabled() const
{
	QString value = placebo_settings.value("placebo_settings/lut3d_tricubic", "no").toString();
	bool enabled;
	if(value == "yes")
		enabled = true;
	else
		enabled = false;
	return enabled;
}

void Settings::SetPlaceboGamutMappingLut3dTricubicEnabled(bool enabled)
{
	if(enabled)
		placebo_settings.setValue("placebo_settings/lut3d_tricubic", "yes");
	else
		placebo_settings.setValue("placebo_settings/lut3d_tricubic", "no");
}

bool Settings::GetPlaceboGamutMappingGamutExpansionEnabled() const
{
	QString value = placebo_settings.value("placebo_settings/gamut_expansion", "no").toString();
	bool enabled;
	if(value == "yes")
		enabled = true;
	else
		enabled = false;
	return enabled;
}

void Settings::SetPlaceboGamutMappingGamutExpansionEnabled(bool enabled)
{
	if(enabled)
		placebo_settings.setValue("placebo_settings/gamut_expansion", "yes");
	else
		placebo_settings.setValue("placebo_settings/gamut_expansion", "no");
}

static const QMap<PlaceboToneMappingFunction, QString> placebo_tone_mapping_function_values = {
	{ PlaceboToneMappingFunction::Clip, "clip" },
	{ PlaceboToneMappingFunction::Spline, "spline" },
	{ PlaceboToneMappingFunction::St209440, "st2094-40" },
	{ PlaceboToneMappingFunction::St209410, "st2094-10" },
	{ PlaceboToneMappingFunction::Bt2390, "bt2390" },
	{ PlaceboToneMappingFunction::Bt2446a, "bt2446a" },
	{ PlaceboToneMappingFunction::Reinhard, "reinhard" },
	{ PlaceboToneMappingFunction::Mobius, "mobius" },
	{ PlaceboToneMappingFunction::Hable, "hable" },
	{ PlaceboToneMappingFunction::Gamma, "gamma" },
	{ PlaceboToneMappingFunction::Linear, "linear" },
	{ PlaceboToneMappingFunction::LinearLight, "linearlight" },
};

static const PlaceboToneMappingFunction placebo_tone_mapping_function_default = PlaceboToneMappingFunction::Spline;

PlaceboToneMappingFunction Settings::GetPlaceboToneMappingFunction() const
{
	auto v = placebo_settings.value("placebo_settings/tone_mapping", placebo_tone_mapping_function_values[placebo_tone_mapping_function_default]).toString();
	return placebo_tone_mapping_function_values.key(v, placebo_tone_mapping_function_default);
}

void Settings::SetPlaceboToneMappingFunction(PlaceboToneMappingFunction function)
{
	placebo_settings.setValue("placebo_settings/tone_mapping", placebo_tone_mapping_function_values[function]);
}

float Settings::GetPlaceboToneMappingKneeAdaptation() const
{
	return placebo_settings.value("placebo_settings/knee_adaptation", 0.4).toFloat();
}

void Settings::SetPlaceboToneMappingKneeAdaptation(float knee)
{
	placebo_settings.setValue("placebo_settings/knee_adaptation", QString("%1").arg(knee, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingKneeMinimum() const
{
	return placebo_settings.value("placebo_settings/knee_minimum", 0.1).toFloat();
}

void Settings::SetPlaceboToneMappingKneeMinimum(float knee)
{
	placebo_settings.setValue("placebo_settings/knee_minimum", QString("%1").arg(knee, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingKneeMaximum() const
{
	return placebo_settings.value("placebo_settings/knee_maximum", 0.8).toFloat();
}

void Settings::SetPlaceboToneMappingKneeMaximum(float knee)
{
	placebo_settings.setValue("placebo_settings/knee_maximum", QString("%1").arg(knee, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingKneeDefault() const
{
	return placebo_settings.value("placebo_settings/knee_default", 0.4).toFloat();
}

void Settings::SetPlaceboToneMappingKneeDefault(float knee)
{
	placebo_settings.setValue("placebo_settings/knee_default", QString("%1").arg(knee, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingKneeOffset() const
{
	return placebo_settings.value("placebo_settings/knee_offset", 1.0).toFloat();
}

void Settings::SetPlaceboToneMappingKneeOffset(float knee)
{
	placebo_settings.setValue("placebo_settings/knee_offset", QString("%1").arg(knee, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingSlopeTuning() const
{
	return placebo_settings.value("placebo_settings/slope_tuning", 1.5).toFloat();
}

void Settings::SetPlaceboToneMappingSlopeTuning(float slope)
{
	placebo_settings.setValue("placebo_settings/slope_tuning", QString("%1").arg(slope, 0, 'f', 1));
}

float Settings::GetPlaceboToneMappingSlopeOffset() const
{
	return placebo_settings.value("placebo_settings/slope_offset", 0.2).toFloat();
}

void Settings::SetPlaceboToneMappingSlopeOffset(float offset)
{
	placebo_settings.setValue("placebo_settings/slope_offset", QString("%1").arg(offset, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingSplineContrast() const
{
	return placebo_settings.value("placebo_settings/spline_contrast", 0.5).toFloat();
}

void Settings::SetPlaceboToneMappingSplineContrast(float contrast)
{
	placebo_settings.setValue("placebo_settings/spline_contrast", QString("%1").arg(contrast, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingReinhardContrast() const
{
	return placebo_settings.value("placebo_settings/reinhard_contrast", 0.5).toFloat();
}

void Settings::SetPlaceboToneMappingReinhardContrast(float contrast)
{
	placebo_settings.setValue("placebo_settings/reinhard_contrast", QString("%1").arg(contrast, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingLinearKnee() const
{
	return placebo_settings.value("placebo_settings/linear_knee", 0.3).toFloat();
}

void Settings::SetPlaceboToneMappingLinearKnee(float knee)
{
	placebo_settings.setValue("placebo_settings/linear_knee", QString("%1").arg(knee, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingExposure() const
{
	return placebo_settings.value("placebo_settings/exposure", 1.0).toFloat();
}

void Settings::SetPlaceboToneMappingExposure(float exposure)
{
	placebo_settings.setValue("placebo_settings/exposure", QString("%1").arg(exposure, 0, 'f', 1));
}

bool Settings::GetPlaceboToneMappingInverseToneMappingEnabled() const
{
	QString value = placebo_settings.value("placebo_settings/inverse_tone_mapping", "no").toString();
	bool enabled;
	if(value == "yes")
		enabled = true;
	else
		enabled = false;
	return enabled;
}

void Settings::SetPlaceboToneMappingInverseToneMappingEnabled(bool enabled)
{
	if(enabled)
		placebo_settings.setValue("placebo_settings/inverse_tone_mapping", "yes");
	else
		placebo_settings.setValue("placebo_settings/inverse_tone_mapping", "no");
}

static const QMap<PlaceboToneMappingMetadata, QString> placebo_tone_mapping_metadata_values = {
	{ PlaceboToneMappingMetadata::Any, "any" },
	{ PlaceboToneMappingMetadata::None, "none" },
	{ PlaceboToneMappingMetadata::Hdr10, "hdr10" },
	{ PlaceboToneMappingMetadata::Hdr10Plus, "hdr10plus" },
	{ PlaceboToneMappingMetadata::CieY, "cie_y" },
};

static const PlaceboToneMappingMetadata placebo_tone_mapping_metadata_default = PlaceboToneMappingMetadata::Any;

PlaceboToneMappingMetadata Settings::GetPlaceboToneMappingMetadata() const
{
	auto v = placebo_settings.value("placebo_settings/tone_map_metadata", placebo_tone_mapping_metadata_values[placebo_tone_mapping_metadata_default]).toString();
	return placebo_tone_mapping_metadata_values.key(v, placebo_tone_mapping_metadata_default);
}

void Settings::SetPlaceboToneMappingMetadata(PlaceboToneMappingMetadata function)
{
	placebo_settings.setValue("placebo_settings/tone_map_metadata", placebo_tone_mapping_metadata_values[function]);
}

int Settings::GetPlaceboToneMappingToneLutSize() const
{
	return placebo_settings.value("placebo_settings/tone_lut_size", 256).toInt();
}

void Settings::SetPlaceboToneMappingToneLutSize(int size)
{
	placebo_settings.setValue("placebo_settings/tone_lut_size", size);
}

float Settings::GetPlaceboToneMappingContrastRecovery() const
{
	return placebo_settings.value("placebo_settings/contrast_recovery", 0.0).toFloat();
}

void Settings::SetPlaceboToneMappingContrastRecovery(float recovery)
{
	placebo_settings.setValue("placebo_settings/contrast_recovery", QString("%1").arg(recovery, 0, 'f', 2));
}

float Settings::GetPlaceboToneMappingContrastSmoothness() const
{
	return placebo_settings.value("placebo_settings/contrast_smoothness", 3.5).toFloat();
}

void Settings::SetPlaceboToneMappingContrastSmoothness(float smoothness)
{
	placebo_settings.setValue("placebo_settings/contrast_smoothness", QString("%1").arg(smoothness, 0, 'f', 1));
}

void Settings::LoadProfiles()
{
	profiles.clear();
	int count = default_settings.beginReadArray("profiles");
	for(int i = 0; i<count; i++)
	{
		default_settings.setArrayIndex(i);
		profiles.append(default_settings.value("settings/profile_name").toString());
	}
	default_settings.endArray();
}

void Settings::SaveProfiles()
{
	default_settings.beginWriteArray("profiles");
	for(int i = 0; i<profiles.size(); i++)
	{
		default_settings.setArrayIndex(i);
		default_settings.setValue("settings/profile_name", profiles[i]);
	}
	default_settings.endArray();
}

void Settings::DeleteProfile(QString profile)
{
	QSettings delete_profile(QCoreApplication::organizationName(), QStringLiteral("%1-%2").arg(QCoreApplication::applicationName(), profile));
	registered_hosts.clear();
	manual_hosts.clear();
	controller_mappings.clear();
	SaveRegisteredHosts(&delete_profile);
	SaveHiddenHosts(&delete_profile);
	SaveManualHosts(&delete_profile);
	SaveControllerMappings(&delete_profile);
	delete_profile.remove("settings");
	profiles.removeOne(profile);
	SaveProfiles();
	emit ProfilesUpdated();
	LoadRegisteredHosts();
	LoadHiddenHosts();
	LoadManualHosts();
	LoadControllerMappings();
}

void Settings::LoadRegisteredHosts(QSettings *qsettings)
{
	if(!qsettings)
		qsettings = &settings;
	registered_hosts.clear();
	nickname_registered_hosts.clear();
	ps4s_registered = 0;

	int count = qsettings->beginReadArray("registered_hosts");
	for(int i=0; i<count; i++)
	{
		qsettings->setArrayIndex(i);
		RegisteredHost host = RegisteredHost::LoadFromSettings(qsettings);
		registered_hosts[host.GetServerMAC()] = host;
		nickname_registered_hosts[host.GetServerNickname()] = host;
		if(!chiaki_target_is_ps5(host.GetTarget()))
			ps4s_registered++;
	}
	qsettings->endArray();
	emit RegisteredHostsUpdated();
}

void Settings::SaveRegisteredHosts(QSettings *qsettings)
{
	if(!qsettings)
		qsettings = &settings;
	qsettings->beginWriteArray("registered_hosts");
	int i=0;
	for(const auto &host : registered_hosts)
	{
		qsettings->setArrayIndex(i);
		host.SaveToSettings(qsettings);
		i++;
	}
	qsettings->endArray();
}

void Settings::AddRegisteredHost(const RegisteredHost &host)
{
	registered_hosts[host.GetServerMAC()] = host;
	nickname_registered_hosts[host.GetServerNickname()] = host;
	SaveRegisteredHosts();
	emit RegisteredHostsUpdated();
}

void Settings::RemoveRegisteredHost(const HostMAC &mac)
{
	if(!registered_hosts.contains(mac))
		return;
	registered_hosts.remove(mac);
	SaveRegisteredHosts();
	emit RegisteredHostsUpdated();
}

void Settings::LoadHiddenHosts(QSettings *qsettings)
{
	if(!qsettings)
		qsettings = &settings;
	hidden_hosts.clear();
	int count = qsettings->beginReadArray("hidden_hosts");
	for(int i=0; i<count; i++)
	{
		qsettings->setArrayIndex(i);
		HiddenHost host = HiddenHost::LoadFromSettings(qsettings);
		hidden_hosts[host.GetMAC()] = host;
	}
	qsettings->endArray();
	emit HiddenHostsUpdated();
}

void Settings::SaveHiddenHosts(QSettings *qsettings)
{
	if(!qsettings)
		qsettings = &settings;
	qsettings->beginWriteArray("hidden_hosts");
	int i=0;
	for(const auto &host : hidden_hosts)
	{
		qsettings->setArrayIndex(i);
		host.SaveToSettings(qsettings);
		i++;
	}
	qsettings->endArray();
}

void Settings::AddHiddenHost(const HiddenHost &host)
{
	hidden_hosts[host.GetMAC()] = host;
	SaveHiddenHosts();
	emit HiddenHostsUpdated();
}

void Settings::RemoveHiddenHost(const HostMAC &mac)
{
	if(!hidden_hosts.contains(mac))
		return;
	hidden_hosts.remove(mac);
	SaveHiddenHosts();
	emit HiddenHostsUpdated();
}

void Settings::LoadManualHosts(QSettings *qsettings)
{
	if(!qsettings)
		qsettings = &settings;
	manual_hosts.clear();

	int count = qsettings->beginReadArray("manual_hosts");
	for(int i=0; i<count; i++)
	{
		qsettings->setArrayIndex(i);
		ManualHost host = ManualHost::LoadFromSettings(qsettings);
		if(host.GetID() < 0)
			continue;
		if(manual_hosts_id_next <= host.GetID())
			manual_hosts_id_next = host.GetID() + 1;
		manual_hosts[host.GetID()] = host;
	}
	qsettings->endArray();
	emit ManualHostsUpdated();
}

void Settings::SaveManualHosts(QSettings *qsettings)
{
	if(!qsettings)
		qsettings = &settings;
	qsettings->beginWriteArray("manual_hosts");
	int i=0;
	for(const auto &host : manual_hosts)
	{
		qsettings->setArrayIndex(i);
		host.SaveToSettings(qsettings);
		i++;
	}
	qsettings->endArray();
}

int Settings::SetManualHost(const ManualHost &host)
{
	int id = host.GetID();
	if(id < 0)
		id = manual_hosts_id_next++;
	ManualHost save_host(id, host);
	manual_hosts[id] = std::move(save_host);
	SaveManualHosts();
	emit ManualHostsUpdated();
	return id;
}

void Settings::RemoveManualHost(int id)
{
	manual_hosts.remove(id);
	SaveManualHosts();
	emit ManualHostsUpdated();
}

void Settings::SetControllerMapping(const QString &vidpid, const QString &mapping)
{
	controller_mappings.insert(vidpid, mapping);
	SaveControllerMappings();
	emit ControllerMappingsUpdated();
}

void Settings::RemoveControllerMapping(const QString &vidpid)
{
	controller_mappings.remove(vidpid);
	SaveControllerMappings();
	emit ControllerMappingsUpdated();
}

void Settings::LoadControllerMappings(QSettings *qsettings)
{
	if(!qsettings)
		qsettings = &settings;
	controller_mappings.clear();

	int count = qsettings->beginReadArray("controller_mappings");
	for(int i=0; i<count; i++)
	{
		qsettings->setArrayIndex(i);
		QString vidpid = qsettings->value("vidpid").toString();
		controller_mappings.insert(vidpid, qsettings->value("controller_mapping").toString());
	}
	qsettings->endArray();
	emit ControllerMappingsUpdated();
}

void Settings::SaveControllerMappings(QSettings *qsettings)
{
	if(!qsettings)
		qsettings = &settings;
	qsettings->beginWriteArray("controller_mappings");
	int i=0;
	QMapIterator<QString, QString> j(controller_mappings);
	while (j.hasNext()) {
		qsettings->setArrayIndex(i);
		j.next();
		qsettings->setValue("vidpid", j.key());
		qsettings->setValue("controller_mapping", j.value());
		i++;
	}
	qsettings->endArray();
}

QString Settings::GetChiakiControllerButtonName(int button)
{
	switch(button)
	{
		case CHIAKI_CONTROLLER_BUTTON_CROSS      : return tr("Cross");
		case CHIAKI_CONTROLLER_BUTTON_MOON       : return tr("Moon");
		case CHIAKI_CONTROLLER_BUTTON_BOX        : return tr("Box");
		case CHIAKI_CONTROLLER_BUTTON_PYRAMID    : return tr("Pyramid");
		case CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT  : return tr("D-Pad Left");
		case CHIAKI_CONTROLLER_BUTTON_DPAD_RIGHT : return tr("D-Pad Right");
		case CHIAKI_CONTROLLER_BUTTON_DPAD_UP    : return tr("D-Pad Up");
		case CHIAKI_CONTROLLER_BUTTON_DPAD_DOWN  : return tr("D-Pad Down");
		case CHIAKI_CONTROLLER_BUTTON_L1         : return tr("L1");
		case CHIAKI_CONTROLLER_BUTTON_R1         : return tr("R1");
		case CHIAKI_CONTROLLER_BUTTON_L3         : return tr("L3");
		case CHIAKI_CONTROLLER_BUTTON_R3         : return tr("R3");
		case CHIAKI_CONTROLLER_BUTTON_OPTIONS    : return tr("Options");
		case CHIAKI_CONTROLLER_BUTTON_SHARE      : return tr("Share");
		case CHIAKI_CONTROLLER_BUTTON_TOUCHPAD   : return tr("Touchpad");
		case CHIAKI_CONTROLLER_BUTTON_PS         : return tr("PS");
		case CHIAKI_CONTROLLER_ANALOG_BUTTON_L2  : return tr("L2");
		case CHIAKI_CONTROLLER_ANALOG_BUTTON_R2  : return tr("R2");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_UP)    : return tr("Left Stick Right");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_UP)    : return tr("Left Stick Up");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_UP)   : return tr("Right Stick Right");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_UP)   : return tr("Right Stick Up");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_DOWN)  : return tr("Left Stick Left");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_DOWN)  : return tr("Left Stick Down");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_DOWN) : return tr("Right Stick Left");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_DOWN) : return tr("Right Stick Down");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X) : return tr("Left Stick X");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y) : return tr("Left Stick Y");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X) : return tr("Right Stick X");
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y) : return tr("Right Stick Y");
		case static_cast<int>(ControllerButtonExt::MISC1) : return tr("MIC");
		default: return "Unknown";
	}
}

void Settings::SetControllerButtonMapping(int chiaki_button, Qt::Key key)
{
	auto button_name = GetChiakiControllerButtonName(chiaki_button).replace(' ', '_').toLower();
	settings.setValue("keymap/" + button_name, QKeySequence(key).toString());
}

QMap<int, Qt::Key> Settings::GetControllerMapping()
{
	// Initialize with default values
	QMap<int, Qt::Key> result =
	{
		{CHIAKI_CONTROLLER_BUTTON_CROSS     , Qt::Key::Key_Return},
		{CHIAKI_CONTROLLER_BUTTON_MOON      , Qt::Key::Key_Backspace},
		{CHIAKI_CONTROLLER_BUTTON_BOX       , Qt::Key::Key_Backslash},
		{CHIAKI_CONTROLLER_BUTTON_PYRAMID   , Qt::Key::Key_C},
		{CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT , Qt::Key::Key_Left},
		{CHIAKI_CONTROLLER_BUTTON_DPAD_RIGHT, Qt::Key::Key_Right},
		{CHIAKI_CONTROLLER_BUTTON_DPAD_UP   , Qt::Key::Key_Up},
		{CHIAKI_CONTROLLER_BUTTON_DPAD_DOWN , Qt::Key::Key_Down},
		{CHIAKI_CONTROLLER_BUTTON_L1        , Qt::Key::Key_2},
		{CHIAKI_CONTROLLER_BUTTON_R1        , Qt::Key::Key_3},
		{CHIAKI_CONTROLLER_BUTTON_L3        , Qt::Key::Key_5},
		{CHIAKI_CONTROLLER_BUTTON_R3        , Qt::Key::Key_6},
		{CHIAKI_CONTROLLER_BUTTON_OPTIONS   , Qt::Key::Key_O},
		{CHIAKI_CONTROLLER_BUTTON_SHARE     , Qt::Key::Key_F},
		{CHIAKI_CONTROLLER_BUTTON_TOUCHPAD  , Qt::Key::Key_T},
		{CHIAKI_CONTROLLER_BUTTON_PS        , Qt::Key::Key_Escape},
		{CHIAKI_CONTROLLER_ANALOG_BUTTON_L2 , Qt::Key::Key_1},
		{CHIAKI_CONTROLLER_ANALOG_BUTTON_R2 , Qt::Key::Key_4},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_UP)   , Qt::Key::Key_BracketRight},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_DOWN) , Qt::Key::Key_BracketLeft},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_UP)   , Qt::Key::Key_Insert},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_DOWN) , Qt::Key::Key_Delete},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_UP)  , Qt::Key::Key_Equal},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_DOWN), Qt::Key::Key_Minus},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_UP)  , Qt::Key::Key_PageUp},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_DOWN), Qt::Key::Key_PageDown}
	};

	// Then fill in from settings
	auto chiaki_buttons = result.keys();
	for(auto chiaki_button : chiaki_buttons)
	{
		auto button_name = GetChiakiControllerButtonName(chiaki_button).replace(' ', '_').toLower();
		if(settings.contains("keymap/" + button_name))
			result[static_cast<int>(chiaki_button)] = QKeySequence(settings.value("keymap/" + button_name).toString())[0].key();
	}

	return result;
}

void Settings::ClearKeyMapping()
{
	// Initialize with default values
	QMap<int, Qt::Key> result =
	{
		{CHIAKI_CONTROLLER_BUTTON_CROSS     , Qt::Key::Key_Return},
		{CHIAKI_CONTROLLER_BUTTON_MOON      , Qt::Key::Key_Backspace},
		{CHIAKI_CONTROLLER_BUTTON_BOX       , Qt::Key::Key_Backslash},
		{CHIAKI_CONTROLLER_BUTTON_PYRAMID   , Qt::Key::Key_C},
		{CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT , Qt::Key::Key_Left},
		{CHIAKI_CONTROLLER_BUTTON_DPAD_RIGHT, Qt::Key::Key_Right},
		{CHIAKI_CONTROLLER_BUTTON_DPAD_UP   , Qt::Key::Key_Up},
		{CHIAKI_CONTROLLER_BUTTON_DPAD_DOWN , Qt::Key::Key_Down},
		{CHIAKI_CONTROLLER_BUTTON_L1        , Qt::Key::Key_2},
		{CHIAKI_CONTROLLER_BUTTON_R1        , Qt::Key::Key_3},
		{CHIAKI_CONTROLLER_BUTTON_L3        , Qt::Key::Key_5},
		{CHIAKI_CONTROLLER_BUTTON_R3        , Qt::Key::Key_6},
		{CHIAKI_CONTROLLER_BUTTON_OPTIONS   , Qt::Key::Key_O},
		{CHIAKI_CONTROLLER_BUTTON_SHARE     , Qt::Key::Key_F},
		{CHIAKI_CONTROLLER_BUTTON_TOUCHPAD  , Qt::Key::Key_T},
		{CHIAKI_CONTROLLER_BUTTON_PS        , Qt::Key::Key_Escape},
		{CHIAKI_CONTROLLER_ANALOG_BUTTON_L2 , Qt::Key::Key_1},
		{CHIAKI_CONTROLLER_ANALOG_BUTTON_R2 , Qt::Key::Key_4},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_UP)   , Qt::Key::Key_BracketRight},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_DOWN) , Qt::Key::Key_BracketLeft},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_UP)   , Qt::Key::Key_Insert},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_DOWN) , Qt::Key::Key_Delete},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_UP)  , Qt::Key::Key_Equal},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_DOWN), Qt::Key::Key_Minus},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_UP)  , Qt::Key::Key_PageUp},
		{static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_DOWN), Qt::Key::Key_PageDown}
	};

	// Then fill in from settings
	auto chiaki_buttons = result.keys();
	for(auto chiaki_button : chiaki_buttons)
	{
		auto button_name = GetChiakiControllerButtonName(chiaki_button).replace(' ', '_').toLower();
		if(settings.contains("keymap/" + button_name))
			settings.remove("keymap/" + button_name);
	}
}

QMap<Qt::Key, int> Settings::GetControllerMappingForDecoding()
{
	auto map = GetControllerMapping();
	QMap<Qt::Key, int> result;
	for(auto it = map.begin(); it != map.end(); ++it)
	{
		result[it.value()] = it.key();
	}
	return result;
}
