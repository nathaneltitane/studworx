#pragma once

#include "sw_profile.h"
#include <QStringList>
#include <optional>
#include <vector>

class swPreferences;

// The turntable settings, each with one command line option, one settings key and one preferences row.
enum class swTurntableProperty
{
	IdleDuration,
	TurnTime,
	Axis,
	Directories,
	Order,
	Change,
	Screens,
	Models,
	FrameRate,
	Count
};

// One turntable setting: its option, settings key, values or range and help.
struct swTurntablePropertyInformation
{
	swTurntableProperty mProperty;
	SW_PROFILE_KEY mProfileKey;
	const char* mOptionName;
	std::vector<const char*> mValueNames;
	std::vector<const char*> mDisplayNames;
	int mMinimum;
	int mMaximum;
	const char* mValueHint;
	const char* mUnit;
	const char* mHelp;

	bool IsChoice() const
	{
		return !mValueNames.empty();
	}
};

// Turntable values given on the command line, unset ones come from the preferences.
struct swTurntableOptions
{
	bool mEnabled = false;
	QString mPath;
	std::optional<int> mValues[static_cast<int>(swTurntableProperty::Count)];
};

#define SW_TURNTABLE_OPTION "--turntable"

const std::vector<swTurntablePropertyInformation>& swGetTurntableProperties();
const swTurntablePropertyInformation& swGetTurntablePropertyInformation(swTurntableProperty Property);

int swGetTurntableValue(const swPreferences& Preferences, swTurntableProperty Property);
void swSetTurntableValue(swPreferences& Preferences, swTurntableProperty Property, int Value);
int swClampTurntableValue(swTurntableProperty Property, int Value);

QStringList swGetTurntableDisplayNames(swTurntableProperty Property);
std::optional<swTurntableProperty> swFindTurntableOption(const QString& Option);
std::optional<int> swParseTurntableValue(swTurntableProperty Property, const QString& Text);
QString swGetTurntableHelp();

void swLoadTurntablePreferences(swPreferences& Preferences);
void swSaveTurntablePreferences(const swPreferences& Preferences);
void swApplyTurntableOptions(swPreferences& Preferences, const swTurntableOptions& Options);
