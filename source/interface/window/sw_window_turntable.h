#pragma once

#include "sw_math.h"
#include "sw_turntable_selection.h"
#include <QElapsedTimer>
#include <QObject>
#include <QPoint>
#include <QTimer>
#include <memory>
#include <vector>

class Project;
class QScreen;
class swModel;
class swCamera;
class swViewWidget;
class swPreferences;

// Shows models turning full screen, the open model after idle time in the main window or the models of a directory on its own.
class swTurntable : public QObject
{
	Q_OBJECT

public:
	explicit swTurntable(QObject* Parent = nullptr);
	~swTurntable() override;

	bool Start(const swPreferences& Settings, swModel* CurrentModel, const swCamera* StartCamera, bool HandleInput);
	void Stop(bool Immediate = false);

	bool IsActive() const
	{
		return !mScreens.empty();
	}

	qint64 GetElapsed() const
	{
		return mClock.isValid() ? mClock.elapsed() : 0;
	}

	const swTurntableSelection& GetSelection() const
	{
		return mSelection;
	}

signals:
	void Finished();
	void ModelShown(const QString& FileName);

protected:
	struct swTurntableScreen
	{
		QScreen* mScreen = nullptr;
		swViewWidget* mWidget = nullptr;
		std::shared_ptr<Project> mProject;
		swModel* mModel = nullptr;
		QString mFileName;
		swVector3 mCenter;
		float mRadius = 0.0f;
		float mStartAngle = 0.0f;
	};

	bool eventFilter(QObject* Object, QEvent* Event) override;

	std::shared_ptr<Project> LoadNextProject(QString& FileName);
	static void RemoveWidget(swViewWidget* Widget, std::shared_ptr<Project> WidgetProject, bool Immediate);
	bool ShowModel(swTurntableScreen& Screen, std::shared_ptr<Project> ModelProject, swModel* Model, const QString& FileName, float StartAngle);
	void ShowNextModels();
	void UpdateScreen(swTurntableScreen& Screen);
	void Update();

	std::vector<swTurntableScreen> mScreens;
	swTurntableSelection mSelection;
	QTimer mFrameTimer;
	QTimer mChangeTimer;
	QElapsedTimer mClock;
	QPoint mCursorPosition;
	bool mHandleInput = false;
	bool mDifferentModels = false;
	int mTurnTime = 30;
	swVector3 mAxis;
	swVector3 mSide;
	swVector3 mFront;
};
