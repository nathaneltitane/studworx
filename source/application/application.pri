# Application start, settings, commands and shortcuts.

INCLUDEPATH += $$PWD

SOURCES += \
	$$PWD/sw_application.cpp \
	$$PWD/sw_application_command_line.cpp \
	$$PWD/sw_application_library.cpp \
	$$PWD/sw_application_preferences.cpp \
	$$PWD/sw_commands.cpp \
	$$PWD/sw_main.cpp \
	$$PWD/sw_migration.cpp \
	$$PWD/sw_profile.cpp \
	$$PWD/sw_shortcuts.cpp \
	$$PWD/sw_turntable_properties.cpp

HEADERS += \
	$$PWD/sw_application.h \
	$$PWD/sw_commands.h \
	$$PWD/sw_global.h \
	$$PWD/sw_migration.h \
	$$PWD/sw_profile.h \
	$$PWD/sw_shortcuts.h \
	$$PWD/sw_turntable_properties.h
