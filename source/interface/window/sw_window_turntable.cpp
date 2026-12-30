#include "sw_global.h"
#include "sw_window_turntable.h"
#include "sw_application.h"
#include "sw_project.h"
#include "sw_model.h"
#include "sw_object_camera.h"
#include "sw_view.h"
#include "sw_view_widget.h"
#include <QApplication>
#include <QCursor>
#include <QScreen>
#include <QWindow>

// camera height above the turning plane and the side a directory model starts from

#define SW_TURNTABLE_LATITUDE_DEGREES 25.0f
#define SW_TURNTABLE_START_ANGLE_DEGREES 45.0f
#define SW_TURNTABLE_RADIUS_MINIMUM 10.0f

swTurntable::swTurntable(QObject* Parent)
	: QObject(Parent)
{
	connect(&mFrameTimer, &QTimer::timeout, this, &swTurntable::Update);
	connect(&mChangeTimer, &QTimer::timeout, this, &swTurntable::ShowNextModels);
}

// windows close at once, no event loop is left to close them later

swTurntable::~swTurntable()
{
	Stop(true);
}

// use to show the turntable on the chosen screens, the models of the directory setting or else the open model
bool swTurntable::Start(const swPreferences& Settings, swModel* CurrentModel, const swCamera* StartCamera, bool HandleInput)
{
	if (IsActive())
		return true;

	// axes in x y z order

	const swVector3 Axes[3] = { swVector3(1.0f, 0.0f, 0.0f), swVector3(0.0f, 1.0f, 0.0f), swVector3(0.0f, 0.0f, 1.0f) };
	const int AxisIndex = static_cast<int>(Settings.mTurntableAxis);

	mAxis = Axes[AxisIndex];
	mSide = Axes[(AxisIndex + 1) % 3];
	mFront = Axes[(AxisIndex + 2) % 3];
	mTurnTime = qMax(Settings.mTurntableTurnTime, 1);
	mHandleInput = HandleInput;
	mDifferentModels = Settings.mTurntableModels == swTurntableModels::Different;

	QList<QScreen*> Screens;

	if (Settings.mTurntableScreens == swTurntableScreens::All)
		Screens = QGuiApplication::screens();
	else if (QGuiApplication::primaryScreen())
		Screens.append(QGuiApplication::primaryScreen());

	if (Screens.isEmpty())
		return false;

	mScreens.resize(Screens.size());

	for (int ScreenIndex = 0; ScreenIndex < Screens.size(); ScreenIndex++)
		mScreens[ScreenIndex].mScreen = Screens[ScreenIndex];

	bool Shown = false;

	if (Settings.mTurntableDirectory.isEmpty())
	{
		// the open model turns from the side the active view shows

		if (CurrentModel)
		{
			float StartAngle = SW_TURNTABLE_START_ANGLE_DEGREES * SW_DEGREES_TO_RADIANS;
			swVector3 Min, Max;

			if (StartCamera && CurrentModel->GetVisiblePartsBoundingBox(Min, Max))
			{
				const swVector3 Direction = StartCamera->GetSectionPosition(SW_CAMERA_SECTION_POSITION) - (Min + Max) * 0.5f;
				StartAngle = atan2f(swDot(Direction, mFront), swDot(Direction, mSide));
			}

			for (swTurntableScreen& Screen : mScreens)
				Shown = ShowModel(Screen, nullptr, CurrentModel, QString(), StartAngle) || Shown;
		}
	}
	else
	{
		mSelection.SetSource(Settings.mTurntableDirectory, Settings.mTurntableDirectories, Settings.mTurntableOrder);
		ShowNextModels();

		for (const swTurntableScreen& Screen : mScreens)
			Shown = Shown || Screen.mWidget;

		if (Settings.mTurntableChange > 0)
			mChangeTimer.start(Settings.mTurntableChange * 1000);
	}

	if (!Shown)
	{
		Stop();
		return false;
	}

	mCursorPosition = QCursor::pos();
	mClock.start();
	Update();

	if (mHandleInput)
		qApp->installEventFilter(this);

	mFrameTimer.start(1000 / qMax(Settings.mTurntableFrameRate, 1));

	return true;
}

void swTurntable::Stop(bool Immediate)
{
	mFrameTimer.stop();
	mChangeTimer.stop();

	if (mHandleInput)
		qApp->removeEventFilter(this);

	for (swTurntableScreen& Screen : mScreens)
		RemoveWidget(Screen.mWidget, Screen.mProject, Immediate);

	mScreens.clear();
	mClock.invalidate();
}

// use to close a turntable window, later by default since input may still reach it, and keep its model until it is gone
void swTurntable::RemoveWidget(swViewWidget* Widget, std::shared_ptr<Project> WidgetProject, bool Immediate)
{
	if (!Widget)
		return;

	if (Immediate)
	{
		delete Widget;
		return;
	}

	if (WidgetProject)
		QObject::connect(Widget, &QObject::destroyed, [WidgetProject]() {});

	Widget->hide();
	Widget->deleteLater();
}

// use to load the next model of the directory, files that fail to load or show nothing are skipped for good
std::shared_ptr<Project> swTurntable::LoadNextProject(QString& FileName)
{
	while (!mSelection.IsEmpty())
	{
		FileName = mSelection.Next();

		std::shared_ptr<Project> LoadedProject = std::make_shared<Project>(true);
		swVector3 Min, Max;

		if (LoadedProject->Load(FileName, false) && LoadedProject->GetActiveModel() && LoadedProject->GetActiveModel()->GetVisiblePartsBoundingBox(Min, Max))
			return LoadedProject;

		mSelection.Skip(FileName);
	}

	FileName.clear();

	return nullptr;
}

// use to give every screen its next model, one shared model or one each
void swTurntable::ShowNextModels()
{
	const float StartAngle = SW_TURNTABLE_START_ANGLE_DEGREES * SW_DEGREES_TO_RADIANS;
	std::shared_ptr<Project> SharedProject;
	QString SharedFileName;

	for (swTurntableScreen& Screen : mScreens)
	{
		std::shared_ptr<Project> ScreenProject;
		QString FileName;

		if (mDifferentModels || !SharedProject)
		{
			ScreenProject = LoadNextProject(FileName);

			if (!mDifferentModels)
			{
				SharedProject = ScreenProject;
				SharedFileName = FileName;
			}
		}
		else
		{
			ScreenProject = SharedProject;
			FileName = SharedFileName;
		}

		if (ScreenProject)
			ShowModel(Screen, ScreenProject, ScreenProject->GetActiveModel(), FileName, StartAngle);
	}

	if (mClock.isValid())
		mClock.start();
}

// use to put a model on one screen, the new window shows before the old one closes so the screen never flashes
bool swTurntable::ShowModel(swTurntableScreen& Screen, std::shared_ptr<Project> ModelProject, swModel* Model, const QString& FileName, float StartAngle)
{
	swVector3 Min, Max;

	if (!Model || !Model->GetVisiblePartsBoundingBox(Min, Max))
		return false;

	swView* View = new swView(swViewType::Turntable, Model);
	View->SetCamera(View->GetCamera(), true);
	View->GetCamera()->SetProjection(swCameraProjection::Perspective);

	swViewWidget* Widget = new swViewWidget(nullptr, View);
	Widget->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
	Widget->setCursor(Qt::BlankCursor);

	// the window belongs to its screen before it shows, a separate x screen cannot be reached by geometry alone

	Widget->winId();

	if (Widget->windowHandle())
		Widget->windowHandle()->setScreen(Screen.mScreen);

	Widget->setGeometry(Screen.mScreen->geometry());

	swViewWidget* PreviousWidget = Screen.mWidget;
	std::shared_ptr<Project> PreviousProject = Screen.mProject;

	Screen.mWidget = Widget;
	Screen.mProject = ModelProject;
	Screen.mModel = Model;
	Screen.mFileName = FileName;
	Screen.mCenter = (Min + Max) * 0.5f;
	Screen.mRadius = qMax(swLength(Max - Min) * 0.5f, SW_TURNTABLE_RADIUS_MINIMUM);
	Screen.mStartAngle = StartAngle;

	UpdateScreen(Screen);
	Widget->showFullScreen();

	RemoveWidget(PreviousWidget, PreviousProject, false);

	if (!FileName.isEmpty())
		emit ModelShown(FileName);

	return true;
}

// use to place one screen's camera on its circle around the model
void swTurntable::UpdateScreen(swTurntableScreen& Screen)
{
	swView* View = Screen.mWidget->GetView();
	swCamera* Camera = View->GetCamera();

	// fit bounds in the narrower field

	const float Aspect = static_cast<float>(qMax(Screen.mWidget->width(), 1)) / qMax(Screen.mWidget->height(), 1);
	const float HalfHeight = Camera->m_fovy * 0.5f * SW_DEGREES_TO_RADIANS;
	const float HalfField = qMin(HalfHeight, atanf(tanf(HalfHeight) * Aspect));
	const float Distance = Screen.mRadius / sinf(HalfField);

	const float Turn = GetElapsed() / 1000.0f / mTurnTime;
	const float Angle = Screen.mStartAngle + Turn * 2.0f * SW_PI;
	const float Latitude = SW_TURNTABLE_LATITUDE_DEGREES * SW_DEGREES_TO_RADIANS;
	const swVector3 Radial = mSide * cosf(Angle) + mFront * sinf(Angle);
	const swVector3 Position = Screen.mCenter + (Radial * cosf(Latitude) + mAxis * sinf(Latitude)) * Distance;

	// z stays upright

	const swVector3 Up = mAxis.z > 0.0f ? mAxis : swCross(mAxis, Radial);

	Camera->m_zFar = qMax(Camera->m_zFar, Distance + Screen.mRadius * 2.0f);
	Camera->SetViewpoint(Position, Screen.mCenter, Up);
	View->Redraw();
}

void swTurntable::Update()
{
	for (swTurntableScreen& Screen : mScreens)
		if (Screen.mWidget)
			UpdateScreen(Screen);
}

// use to end the turntable on any input when it runs on its own, the input itself does nothing else
bool swTurntable::eventFilter(QObject* Object, QEvent* Event)
{
	switch (Event->type())
	{
	case QEvent::MouseMove:
		if (QCursor::pos() == mCursorPosition)
			break;

		emit Finished();
		return true;

	case QEvent::KeyPress:
	case QEvent::MouseButtonPress:
	case QEvent::MouseButtonDblClick:
	case QEvent::Wheel:
	case QEvent::TouchBegin:
	case QEvent::TabletPress:
		emit Finished();
		return true;

	default:
		break;
	}

	return QObject::eventFilter(Object, Event);
}
