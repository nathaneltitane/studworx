#include "sw_global.h"
#include "sw_turntable_properties.h"
#include "sw_application.h"

// display names share the preferences dialog context so existing translations still apply

static const std::vector<swTurntablePropertyInformation> gTurntableProperties =
{
	{
		swTurntableProperty::IdleDuration, SW_PROFILE_TURNTABLE_IDLE_DURATION, nullptr, {}, {}, 0, 7200, nullptr, QT_TRANSLATE_NOOP("swPreferencesDialog", "s"), nullptr
	},
	{
		swTurntableProperty::TurnTime, SW_PROFILE_TURNTABLE_TURN_TIME, "--turntable-turn-time", {}, {}, 5, 600, QT_TRANSLATE_NOOP("swApplication", "<seconds>"), QT_TRANSLATE_NOOP("swPreferencesDialog", "s"),
		QT_TRANSLATE_NOOP("swApplication", "Set how long the model takes for one full turn.")
	},
	{
		swTurntableProperty::Axis, SW_PROFILE_TURNTABLE_AXIS, "--turntable-axis", { "x", "y", "z" },
		{ QT_TRANSLATE_NOOP("swPreferencesDialog", "X Axis"), QT_TRANSLATE_NOOP("swPreferencesDialog", "Y Axis"), QT_TRANSLATE_NOOP("swPreferencesDialog", "Z Axis") }, 0, 0, nullptr, nullptr,
		QT_TRANSLATE_NOOP("swApplication", "Set the axis the model turns around, z turns it upright.")
	},
	{
		swTurntableProperty::Directories, SW_PROFILE_TURNTABLE_DIRECTORIES, "--turntable-directories", { "top", "all" },
		{ QT_TRANSLATE_NOOP("swPreferencesDialog", "Top Directory"), QT_TRANSLATE_NOOP("swPreferencesDialog", "All Directories") }, 0, 0, nullptr, nullptr,
		QT_TRANSLATE_NOOP("swApplication", "Read models from the directory only, or from its subdirectories too.")
	},
	{
		swTurntableProperty::Order, SW_PROFILE_TURNTABLE_ORDER, "--turntable-order", { "random", "name" },
		{ QT_TRANSLATE_NOOP("swPreferencesDialog", "Random"), QT_TRANSLATE_NOOP("swPreferencesDialog", "Name") }, 0, 0, nullptr, nullptr,
		QT_TRANSLATE_NOOP("swApplication", "Show the models of a directory at random, every model once before any repeats, or by name.")
	},
	{
		swTurntableProperty::Change, SW_PROFILE_TURNTABLE_CHANGE, "--turntable-change", {}, {}, 0, 3600, QT_TRANSLATE_NOOP("swApplication", "<seconds>"), QT_TRANSLATE_NOOP("swPreferencesDialog", "s"),
		QT_TRANSLATE_NOOP("swApplication", "Set how long each model shows before the next one, 0 keeps the first.")
	},
	{
		swTurntableProperty::Screens, SW_PROFILE_TURNTABLE_SCREENS, "--turntable-screens", { "primary", "all" },
		{ QT_TRANSLATE_NOOP("swPreferencesDialog", "Primary Screen"), QT_TRANSLATE_NOOP("swPreferencesDialog", "All Screens") }, 0, 0, nullptr, nullptr,
		QT_TRANSLATE_NOOP("swApplication", "Fill the primary screen only, or every screen.")
	},
	{
		swTurntableProperty::Models, SW_PROFILE_TURNTABLE_MODELS, "--turntable-models", { "same", "different" },
		{ QT_TRANSLATE_NOOP("swPreferencesDialog", "Same Model"), QT_TRANSLATE_NOOP("swPreferencesDialog", "Different Models") }, 0, 0, nullptr, nullptr,
		QT_TRANSLATE_NOOP("swApplication", "Show the same model on every screen, or a different one on each.")
	},
	{
		swTurntableProperty::FrameRate, SW_PROFILE_TURNTABLE_FRAME_RATE, "--turntable-frame-rate", {}, {}, 5, 120, QT_TRANSLATE_NOOP("swApplication", "<frames>"), QT_TRANSLATE_NOOP("swPreferencesDialog", "fps"),
		QT_TRANSLATE_NOOP("swApplication", "Set how many frames a second the model turns at, fewer use less graphics power.")
	}
};

const std::vector<swTurntablePropertyInformation>& swGetTurntableProperties()
{
	return gTurntableProperties;
}

const swTurntablePropertyInformation& swGetTurntablePropertyInformation(swTurntableProperty Property)
{
	return gTurntableProperties[static_cast<size_t>(Property)];
}

// use to read one turntable setting as a number, choices as their index
int swGetTurntableValue(const swPreferences& Preferences, swTurntableProperty Property)
{
	switch (Property)
	{
	case swTurntableProperty::IdleDuration:
		return Preferences.mTurntableIdleDuration;

	case swTurntableProperty::TurnTime:
		return Preferences.mTurntableTurnTime;

	case swTurntableProperty::Axis:
		return static_cast<int>(Preferences.mTurntableAxis);

	case swTurntableProperty::Directories:
		return static_cast<int>(Preferences.mTurntableDirectories);

	case swTurntableProperty::Order:
		return static_cast<int>(Preferences.mTurntableOrder);

	case swTurntableProperty::Change:
		return Preferences.mTurntableChange;

	case swTurntableProperty::Screens:
		return static_cast<int>(Preferences.mTurntableScreens);

	case swTurntableProperty::Models:
		return static_cast<int>(Preferences.mTurntableModels);

	case swTurntableProperty::FrameRate:
		return Preferences.mTurntableFrameRate;

	case swTurntableProperty::Count:
		break;
	}

	return 0;
}

// use to keep a value inside the range or the choices of its setting
int swClampTurntableValue(swTurntableProperty Property, int Value)
{
	const swTurntablePropertyInformation& Information = swGetTurntablePropertyInformation(Property);

	if (Information.IsChoice())
		return qBound(0, Value, static_cast<int>(Information.mValueNames.size()) - 1);

	return qBound(Information.mMinimum, Value, Information.mMaximum);
}

void swSetTurntableValue(swPreferences& Preferences, swTurntableProperty Property, int Value)
{
	Value = swClampTurntableValue(Property, Value);

	switch (Property)
	{
	case swTurntableProperty::IdleDuration:
		Preferences.mTurntableIdleDuration = Value;
		break;

	case swTurntableProperty::TurnTime:
		Preferences.mTurntableTurnTime = Value;
		break;

	case swTurntableProperty::Axis:
		Preferences.mTurntableAxis = static_cast<swTurntableAxis>(Value);
		break;

	case swTurntableProperty::Directories:
		Preferences.mTurntableDirectories = static_cast<swTurntableDirectories>(Value);
		break;

	case swTurntableProperty::Order:
		Preferences.mTurntableOrder = static_cast<swTurntableOrder>(Value);
		break;

	case swTurntableProperty::Change:
		Preferences.mTurntableChange = Value;
		break;

	case swTurntableProperty::Screens:
		Preferences.mTurntableScreens = static_cast<swTurntableScreens>(Value);
		break;

	case swTurntableProperty::Models:
		Preferences.mTurntableModels = static_cast<swTurntableModels>(Value);
		break;

	case swTurntableProperty::FrameRate:
		Preferences.mTurntableFrameRate = Value;
		break;

	case swTurntableProperty::Count:
		break;
	}
}

QStringList swGetTurntableDisplayNames(swTurntableProperty Property)
{
	QStringList DisplayNames;

	for (const char* DisplayName : swGetTurntablePropertyInformation(Property).mDisplayNames)
		DisplayNames.append(QCoreApplication::translate("swPreferencesDialog", DisplayName));

	return DisplayNames;
}

std::optional<swTurntableProperty> swFindTurntableOption(const QString& Option)
{
	for (const swTurntablePropertyInformation& Information : gTurntableProperties)
		if (Information.mOptionName && Option == QLatin1String(Information.mOptionName))
			return Information.mProperty;

	return std::nullopt;
}

// use to read a command line value, a choice name or a whole number inside the range
std::optional<int> swParseTurntableValue(swTurntableProperty Property, const QString& Text)
{
	const swTurntablePropertyInformation& Information = swGetTurntablePropertyInformation(Property);

	if (Information.IsChoice())
	{
		for (size_t ValueIndex = 0; ValueIndex < Information.mValueNames.size(); ValueIndex++)
			if (Text.compare(QLatin1String(Information.mValueNames[ValueIndex]), Qt::CaseInsensitive) == 0)
				return static_cast<int>(ValueIndex);

		return std::nullopt;
	}

	bool Valid = false;
	const int Value = Text.toInt(&Valid);

	if (!Valid || Value < Information.mMinimum || Value > Information.mMaximum)
		return std::nullopt;

	return Value;
}

// use to write the command line help of the turntable options
QString swGetTurntableHelp()
{
	QString Help = QCoreApplication::translate("swApplication", "  %1 [path]: Show a model, or the models of a directory, turning full screen until any input, the turntable directory of the preferences without a path. The options below default to the turntable preferences.\n").arg(QLatin1String(SW_TURNTABLE_OPTION));

	for (const swTurntablePropertyInformation& Information : gTurntableProperties)
	{
		if (!Information.mOptionName)
			continue;

		QString Values;

		if (Information.IsChoice())
		{
			QStringList ValueNames;

			for (const char* ValueName : Information.mValueNames)
				ValueNames.append(QLatin1String(ValueName));

			Values = QLatin1Char('<') + ValueNames.join(QLatin1Char('|')) + QLatin1Char('>');
		}
		else
			Values = QCoreApplication::translate("swApplication", Information.mValueHint) + QString::fromLatin1(" (%1-%2)").arg(Information.mMinimum).arg(Information.mMaximum);

		Help += QString::fromLatin1("  %1 %2: %3\n").arg(QLatin1String(Information.mOptionName), Values, QCoreApplication::translate("swApplication", Information.mHelp));
	}

	return Help;
}

void swLoadTurntablePreferences(swPreferences& Preferences)
{
	Preferences.mTurntableDirectory = swGetProfileString(SW_PROFILE_TURNTABLE_DIRECTORY);

	for (const swTurntablePropertyInformation& Information : gTurntableProperties)
		swSetTurntableValue(Preferences, Information.mProperty, swGetProfileInteger(Information.mProfileKey));
}

void swSaveTurntablePreferences(const swPreferences& Preferences)
{
	swSetProfileString(SW_PROFILE_TURNTABLE_DIRECTORY, Preferences.mTurntableDirectory);

	for (const swTurntablePropertyInformation& Information : gTurntableProperties)
		swSetProfileInteger(Information.mProfileKey, swGetTurntableValue(Preferences, Information.mProperty));
}

// use to let command line values override the preferences for this run only
void swApplyTurntableOptions(swPreferences& Preferences, const swTurntableOptions& Options)
{
	if (!Options.mPath.isEmpty())
		Preferences.mTurntableDirectory = Options.mPath;

	for (const swTurntablePropertyInformation& Information : gTurntableProperties)
	{
		const std::optional<int>& Value = Options.mValues[static_cast<int>(Information.mProperty)];

		if (Value)
			swSetTurntableValue(Preferences, Information.mProperty, *Value);
	}
}
