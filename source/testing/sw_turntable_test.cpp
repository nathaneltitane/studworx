#include "sw_global.h"
#include "sw_tests.h"
#include "sw_turntable_selection.h"
#include <QScopeGuard>

// use to write a small model of one brick from the test library, or an empty file without a brick
static void swWriteTurntableModel(const QString& FileName, int ColorIndex)
{
	QFile Model(FileName);
	QVERIFY(Model.open(QIODevice::WriteOnly));

	if (ColorIndex <= 0)
		return;

	Model.write(QString("0 Turntable Test\r\n1 %1 0 0 0 1 0 0 0 1 0 0 0 1 3001.dat\r\n").arg(ColorIndex).toLatin1());
}

// use to write a parts library of one flat brick
static void swWriteTurntableLibrary(const QString& Directory)
{
	QVERIFY(QDir(Directory).mkpath("parts"));

	QFile Part(QDir(Directory).filePath("parts/3001.dat"));
	QVERIFY(Part.open(QIODevice::WriteOnly));
	Part.write("0 Brick  2 x  4\r\n0 Name: 3001.dat\r\n4 16 -40 0 -20 40 0 -20 40 0 20 -40 0 20\r\n");
}

// a directory source lists every model type the open dialog lists, in natural name order, its subdirectories only with
// all directories, the name order wraps around, the random order shows every model once before any repeats and a new
// round never starts with the model just shown, skipped files are never picked again, and a single file or a
// missing path work too
void swTests::TurntableSelectionPicksModels()
{
	// name order must not lean on the locale, the c locale of build machines has no numeric collation
	const QLocale LocaleDefault;
	QLocale::setDefault(QLocale::c());
	const auto LocaleRestore = qScopeGuard([&LocaleDefault]() { QLocale::setDefault(LocaleDefault); });

	QTemporaryDir Directory;
	QVERIFY(Directory.isValid());
	QVERIFY(QDir(Directory.path()).mkpath("sub"));

	const QStringList TopNames = { "a.ldr", "b2.mpd", "B10.lxf", "c.lcd", "d.dat", "e.lxfml" };

	for (const QString& Name : TopNames)
		swWriteTurntableModel(Directory.filePath(Name), 10);

	swWriteTurntableModel(Directory.filePath("sub/f.ldr"), 10);
	swWriteTurntableModel(Directory.filePath("notes.txt"), 10);

	const auto Names = [&Directory](const QStringList& Files)
	{
		QStringList Result;

		for (const QString& File : Files)
			Result.append(QDir(Directory.path()).relativeFilePath(File));

		return Result;
	};

	swTurntableSelection Selection;

	Selection.SetSource(Directory.path(), swTurntableDirectories::Top, swTurntableOrder::Name);
	QCOMPARE(Names(Selection.GetFiles()), QStringList({ "a.ldr", "b2.mpd", "B10.lxf", "c.lcd", "d.dat", "e.lxfml" }));

	QStringList Shown;

	for (int Index = 0; Index < 8; Index++)
		Shown.append(Names({ Selection.Next() }).first());

	QCOMPARE(Shown, QStringList({ "a.ldr", "b2.mpd", "B10.lxf", "c.lcd", "d.dat", "e.lxfml", "a.ldr", "b2.mpd" }));

	Selection.SetSource(Directory.path(), swTurntableDirectories::All, swTurntableOrder::Random);
	QCOMPARE(Selection.GetFiles().size(), 7);
	QVERIFY(Names(Selection.GetFiles()).contains("sub/f.ldr"));

	Selection.SetSeed(7);

	for (int Round = 0; Round < 20; Round++)
	{
		QStringList RoundFiles;

		for (int Index = 0; Index < 7; Index++)
			RoundFiles.append(Selection.Next());

		const QString Last = RoundFiles.last();
		RoundFiles.sort();

		QStringList AllFiles = Selection.GetFiles();
		AllFiles.sort();

		QCOMPARE(RoundFiles, AllFiles);
		QVERIFY(Selection.Next() != Last);

		for (int Index = 1; Index < 7; Index++)
			Selection.Next();
	}

	const QString Skipped = Selection.GetFiles().first();
	Selection.Skip(Skipped);

	for (int Index = 0; Index < 30; Index++)
		QVERIFY(Selection.Next() != Skipped);

	Selection.SetSource(Directory.filePath("a.ldr"), swTurntableDirectories::All, swTurntableOrder::Random);
	QCOMPARE(Names(Selection.GetFiles()), QStringList({ "a.ldr" }));
	QCOMPARE(Names({ Selection.Next() }), QStringList({ "a.ldr" }));
	QCOMPARE(Names({ Selection.Next() }), QStringList({ "a.ldr" }));

	Selection.SetSource(Directory.filePath("missing"), swTurntableDirectories::All, swTurntableOrder::Random);
	QVERIFY(Selection.IsEmpty());
	QCOMPARE(Selection.Next(), QString());
}

// use to start studworx with a separate configuration, offscreen unless SW_TEST_NATIVE_DISPLAY=1
static QProcessEnvironment swTurntableEnvironment(const QTemporaryDir& Directory)
{
	const QProcessEnvironment SystemEnvironment = QProcessEnvironment::systemEnvironment();
	QProcessEnvironment Environment = SystemEnvironment;

	Environment.insert("XDG_CONFIG_HOME", Directory.filePath("config"));
	Environment.insert("XDG_DATA_HOME", Directory.filePath("data"));
	Environment.insert("XDG_CACHE_HOME", Directory.filePath("cache"));

	if (SystemEnvironment.value("SW_TEST_NATIVE_DISPLAY") != QLatin1String("1"))
		Environment.insert("QT_QPA_PLATFORM", "offscreen");

	return Environment;
}

// the turntable options refuse unknown values, values out of range, settings without --turntable, a missing path and
// exports in the same run, and the help lists every turntable option with its values
void swTests::TurntableOptionsAreChecked()
{
	const QString Binary = QProcessEnvironment::systemEnvironment().value("SW_TEST_BINARY");

	if (Binary.isEmpty())
		QSKIP("SW_TEST_BINARY is not set");

	QTemporaryDir Directory;
	QVERIFY(Directory.isValid());
	swWriteTurntableModel(Directory.filePath("model.ldr"), 10);

	const auto Run = [&Binary, &Directory](const QStringList& Arguments, QString& Output)
	{
		QProcess Process;
		Process.setProcessEnvironment(swTurntableEnvironment(Directory));
		Process.setProcessChannelMode(QProcess::MergedChannels);
		Process.start(Binary, Arguments);

		if (!Process.waitForFinished(30000))
		{
			Process.kill();
			Process.waitForFinished();
			return -1;
		}

		Output = QString::fromLocal8Bit(Process.readAll());
		return Process.exitCode();
	};

	QString Output;

	QCOMPARE(Run({ "--turntable", Directory.path(), "--turntable-order", "bogus" }, Output), 1);
	QVERIFY2(Output.contains("Invalid parameter value specified for the '--turntable-order' option: 'bogus'."), qPrintable(Output));

	QCOMPARE(Run({ "--turntable", Directory.path(), "--turntable-change", "-5" }, Output), 1);
	QVERIFY2(Output.contains("--turntable-change"), qPrintable(Output));

	QCOMPARE(Run({ "--turntable", Directory.path(), "--turntable-frame-rate", "500" }, Output), 1);
	QVERIFY2(Output.contains("Invalid parameter value specified for the '--turntable-frame-rate' option: '500'."), qPrintable(Output));

	QCOMPARE(Run({ "--turntable-order", "name" }, Output), 1);
	QVERIFY2(Output.contains("The '--turntable-order' option needs the '--turntable' option."), qPrintable(Output));

	QCOMPARE(Run({ "--turntable", Directory.filePath("missing") }, Output), 1);
	QVERIFY2(Output.contains("does not exist"), qPrintable(Output));

	QCOMPARE(Run({ "--turntable" }, Output), 1);
	QVERIFY2(Output.contains("or a turntable directory set in the preferences"), qPrintable(Output));

	QCOMPARE(Run({ Directory.filePath("model.ldr"), "--turntable", Directory.path(), "-i", Directory.filePath("image.png") }, Output), 1);
	QVERIFY2(Output.contains("cannot be combined"), qPrintable(Output));

	QCOMPARE(Run({ "--help" }, Output), 0);

	for (const char* Line : { "--turntable [path]", "--turntable-turn-time <seconds> (5-600)", "--turntable-axis <x|y|z>", "--turntable-directories <top|all>", "--turntable-order <random|name>", "--turntable-change <seconds> (0-3600)", "--turntable-screens <primary|all>", "--turntable-models <same|different>", "--turntable-frame-rate <frames> (5-120)" })
		QVERIFY2(Output.contains(QLatin1String(Line)), Line);
}

// a turntable run on a directory shows its models in name order, changing every second and wrapping around, skips a file
// that shows nothing, picks one model per screen and stops with an error when no model in the directory can be shown
void swTests::TurntableShowsDirectoryModels()
{
	const QString Binary = QProcessEnvironment::systemEnvironment().value("SW_TEST_BINARY");

	if (Binary.isEmpty())
		QSKIP("SW_TEST_BINARY is not set");

	QTemporaryDir Directory;
	QVERIFY(Directory.isValid());
	QVERIFY(QDir(Directory.path()).mkpath("models"));
	QVERIFY(QDir(Directory.path()).mkpath("empty"));

	swWriteTurntableLibrary(Directory.filePath("library"));
	swWriteTurntableModel(Directory.filePath("models/a.ldr"), 4);
	swWriteTurntableModel(Directory.filePath("models/b.ldr"), 1);
	swWriteTurntableModel(Directory.filePath("models/broken.ldr"), 0);
	swWriteTurntableModel(Directory.filePath("models/c.mpd"), 2);
	swWriteTurntableModel(Directory.filePath("empty/broken.ldr"), 0);

	QProcess Process;
	Process.setProcessEnvironment(swTurntableEnvironment(Directory));
	Process.start(Binary, { "--library", Directory.filePath("library"), "--turntable", Directory.filePath("models"), "--turntable-order", "name", "--turntable-change", "1", "--turntable-screens", "primary" });
	QVERIFY(Process.waitForStarted());

	QStringList Shown;
	QElapsedTimer Clock;
	Clock.start();

	while (Shown.size() < 5 && Clock.elapsed() < 60000 && Process.state() == QProcess::Running)
	{
		Process.waitForReadyRead(1000);

		while (Process.canReadLine())
		{
			const QString Line = QString::fromLocal8Bit(Process.readLine()).trimmed();

			if (Line.startsWith(QLatin1String("Showing '")))
				Shown.append(QFileInfo(Line.mid(9).chopped(2)).fileName());
		}
	}

	const bool StillRunning = Process.state() == QProcess::Running;

	Process.kill();
	Process.waitForFinished();

	QVERIFY2(StillRunning, qPrintable(QString::fromLocal8Bit(Process.readAllStandardError())));
	QCOMPARE(Shown.mid(0, 5), QStringList({ "a.ldr", "b.ldr", "c.mpd", "a.ldr", "b.ldr" }));

	QProcess EmptyProcess;
	EmptyProcess.setProcessEnvironment(swTurntableEnvironment(Directory));
	EmptyProcess.start(Binary, { "--library", Directory.filePath("library"), "--turntable", Directory.filePath("empty") });
	QVERIFY(EmptyProcess.waitForFinished(60000));
	QCOMPARE(EmptyProcess.exitCode(), 1);
	QVERIFY(QString::fromLocal8Bit(EmptyProcess.readAllStandardError()).contains("No model in"));
}
