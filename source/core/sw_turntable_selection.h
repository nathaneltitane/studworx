#pragma once

#include <QRandomGenerator>
#include <QStringList>

// The folders a turntable folder source reads.
enum class swTurntableFolders
{
	Top,
	All
};

// The order a turntable folder source shows its models in.
enum class swTurntableOrder
{
	Random,
	Name
};

// Picks the models a turntable shows from one model file or a folder of models.
class swTurntableSelection
{
public:
	swTurntableSelection();

	void SetSource(const QString& Path, swTurntableFolders Folders, swTurntableOrder Order);
	void SetSeed(quint32 Seed);
	void Skip(const QString& FileName);

	const QStringList& GetFiles() const
	{
		return mFiles;
	}

	bool IsEmpty() const
	{
		return mFiles.isEmpty();
	}

	QString Next();

	static const QStringList& GetModelSuffixes();

protected:
	void FillQueue();

	QStringList mFiles;
	QStringList mQueue;
	QString mLast;
	swTurntableOrder mOrder = swTurntableOrder::Random;
	QRandomGenerator mRandom;
};
