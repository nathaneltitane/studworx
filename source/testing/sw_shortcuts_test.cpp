#include "sw_global.h"
#include "sw_tests.h"

// imports a poses panel key next to the joints panel key and exports them again, the older
// name the joints panel had must not move the poses key onto the joints panel
void swTests::KeyboardShortcutsKeepPanelKeys()
{
	const QString Binary = QProcessEnvironment::systemEnvironment().value("SW_TEST_BINARY");

	if (Binary.isEmpty())
		QSKIP("SW_TEST_BINARY is not set");

	QTemporaryDir Directory;
	QVERIFY(Directory.isValid());

	QProcessEnvironment Environment = QProcessEnvironment::systemEnvironment();
	Environment.insert("XDG_CONFIG_HOME", Directory.filePath("config"));
	Environment.insert("XDG_DATA_HOME", Directory.filePath("data"));
	Environment.insert("XDG_CACHE_HOME", Directory.filePath("cache"));
	Environment.insert("QT_QPA_PLATFORM", "offscreen");

	const auto Run = [&Binary, &Environment](const QStringList& Arguments)
	{
		QProcess Process;
		Process.setProcessEnvironment(Environment);
		Process.setProcessChannelMode(QProcess::MergedChannels);
		Process.start(Binary, Arguments);

		if (!Process.waitForFinished(30000))
		{
			Process.kill();
			Process.waitForFinished();
			return -1;
		}

		return Process.exitCode();
	};

	QFile Imported(Directory.filePath("imported.txt"));
	QVERIFY(Imported.open(QIODevice::WriteOnly));
	Imported.write("View.Toolbars.Poses=Ctrl+Alt+Shift+W\nView.Toolbars.Joints=Ctrl+Alt+F5\n");
	Imported.close();

	QCOMPARE(Run({ "--import-keyboard-shortcuts", Imported.fileName() }), 0);
	QCOMPARE(Run({ "--export-keyboard-shortcuts", Directory.filePath("exported.txt") }), 0);

	QFile Exported(Directory.filePath("exported.txt"));
	QVERIFY(Exported.open(QIODevice::ReadOnly));
	const QStringList Lines = QString::fromUtf8(Exported.readAll()).split('\n');

	QVERIFY2(Lines.contains("View.Toolbars.Poses=Ctrl+Alt+Shift+W"), qPrintable(Lines.filter("View.Toolbars.").join(' ')));
	QVERIFY2(Lines.contains("View.Toolbars.Joints=Ctrl+Alt+F5"), qPrintable(Lines.filter("View.Toolbars.").join(' ')));
}
