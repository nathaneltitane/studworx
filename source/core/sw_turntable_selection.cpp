#include "sw_turntable_selection.h"
#include <QCollator>
#include <QDirIterator>
#include <QFileInfo>
#include <algorithm>

// model files the open dialog lists

static const QStringList gTurntableModelSuffixes = { QStringLiteral("ldr"), QStringLiteral("mpd"), QStringLiteral("dat"), QStringLiteral("lcd"), QStringLiteral("lxf"), QStringLiteral("lxfml") };

swTurntableSelection::swTurntableSelection()
	: mRandom(QRandomGenerator::securelySeeded())
{
}

const QStringList& swTurntableSelection::GetModelSuffixes()
{
	return gTurntableModelSuffixes;
}

// use to read one model file or every model of a folder, sorted by name so both orders start from the same list
void swTurntableSelection::SetSource(const QString& Path, swTurntableFolders Folders, swTurntableOrder Order)
{
	mFiles.clear();
	mQueue.clear();
	mLast.clear();
	mOrder = Order;

	const QFileInfo SourceInfo(Path);

	if (SourceInfo.isFile())
		mFiles.append(SourceInfo.absoluteFilePath());
	else if (SourceInfo.isDir())
	{
		QStringList Patterns;

		for (const QString& Suffix : gTurntableModelSuffixes)
			Patterns.append(QLatin1String("*.") + Suffix);

		const QDirIterator::IteratorFlags Flags = Folders == swTurntableFolders::All ? QDirIterator::Subdirectories | QDirIterator::FollowSymlinks : QDirIterator::NoIteratorFlags;
		QDirIterator FileIterator(SourceInfo.absoluteFilePath(), Patterns, QDir::Files | QDir::Readable, Flags);

		while (FileIterator.hasNext())
			mFiles.append(FileIterator.next());

		QCollator Collator;
		Collator.setNumericMode(true);
		Collator.setCaseSensitivity(Qt::CaseInsensitive);

		std::sort(mFiles.begin(), mFiles.end(), [&Collator](const QString& First, const QString& Second)
		{
			return Collator.compare(First, Second) < 0;
		});
	}
}

// use to repeat a random order in tests
void swTurntableSelection::SetSeed(quint32 Seed)
{
	mRandom.seed(Seed);
	mQueue.clear();
}

// use to drop a file that failed to load so it is not picked again
void swTurntableSelection::Skip(const QString& FileName)
{
	mFiles.removeAll(FileName);
	mQueue.removeAll(FileName);
}

// use to refill the queue with every file once, shuffled for the random order
void swTurntableSelection::FillQueue()
{
	mQueue = mFiles;

	if (mOrder != swTurntableOrder::Random)
		return;

	for (int Index = mQueue.size() - 1; Index > 0; Index--)
		mQueue.swapItemsAt(Index, static_cast<int>(mRandom.bounded(Index + 1)));

	// a new round does not start with the model just shown

	if (mQueue.size() > 1 && mQueue.first() == mLast)
		mQueue.swapItemsAt(0, mQueue.size() - 1);
}

// use to take the next model, every model once before any repeats
QString swTurntableSelection::Next()
{
	if (mFiles.isEmpty())
		return QString();

	if (mQueue.isEmpty())
		FillQueue();

	mLast = mQueue.takeFirst();

	return mLast;
}
