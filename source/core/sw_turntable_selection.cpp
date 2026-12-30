#include "sw_turntable_selection.h"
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

// use to compare names the way people count, digit runs by value and letters without case, whatever the locale
// qcollator drops its numeric mode under the c locale, so the order is worked out here
static int swTurntableNameCompare(const QString& First, const QString& Second)
{
	int FirstIndex = 0;
	int SecondIndex = 0;

	while (FirstIndex < First.size() && SecondIndex < Second.size())
	{
		if (First[FirstIndex].isDigit() && Second[SecondIndex].isDigit())
		{
			int FirstEnd = FirstIndex;
			int SecondEnd = SecondIndex;

			while (FirstEnd < First.size() && First[FirstEnd].isDigit())
				FirstEnd++;

			while (SecondEnd < Second.size() && Second[SecondEnd].isDigit())
				SecondEnd++;

			// leading zeros do not count, then the longer run is the larger number
			while (FirstIndex < FirstEnd - 1 && First[FirstIndex] == QLatin1Char('0'))
				FirstIndex++;

			while (SecondIndex < SecondEnd - 1 && Second[SecondIndex] == QLatin1Char('0'))
				SecondIndex++;

			const int FirstLength = FirstEnd - FirstIndex;
			const int SecondLength = SecondEnd - SecondIndex;

			if (FirstLength != SecondLength)
				return FirstLength < SecondLength ? -1 : 1;

			const int Digits = QStringView(First).mid(FirstIndex, FirstLength).compare(QStringView(Second).mid(SecondIndex, SecondLength));

			if (Digits != 0)
				return Digits;

			FirstIndex = FirstEnd;
			SecondIndex = SecondEnd;

			continue;
		}

		const ushort FirstLetter = First[FirstIndex].toCaseFolded().unicode();
		const ushort SecondLetter = Second[SecondIndex].toCaseFolded().unicode();

		if (FirstLetter != SecondLetter)
			return FirstLetter < SecondLetter ? -1 : 1;

		FirstIndex++;
		SecondIndex++;
	}

	if (FirstIndex < First.size() || SecondIndex < Second.size())
		return FirstIndex < First.size() ? 1 : -1;

	// names equal but for case or zeros keep one fixed order
	return First.compare(Second);
}

// use to read one model file or every model of a directory, sorted by name so both orders start from the same list
void swTurntableSelection::SetSource(const QString& Path, swTurntableDirectories Directories, swTurntableOrder Order)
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

		const QDirIterator::IteratorFlags Flags = Directories == swTurntableDirectories::All ? QDirIterator::Subdirectories | QDirIterator::FollowSymlinks : QDirIterator::NoIteratorFlags;
		QDirIterator FileIterator(SourceInfo.absoluteFilePath(), Patterns, QDir::Files | QDir::Readable, Flags);

		while (FileIterator.hasNext())
			mFiles.append(FileIterator.next());

		std::sort(mFiles.begin(), mFiles.end(), [](const QString& First, const QString& Second)
		{
			return swTurntableNameCompare(First, Second) < 0;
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
