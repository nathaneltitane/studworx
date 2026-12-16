#include "sw_global.h"
#include "sw_window_main.h"
#include "sw_library_shadow.h"
#include "sw_widget_builder_minifigure.h"
#include "sw_widget_spin_box_double.h"
#include "sw_widget_spin_box.h"
#include "sw_widget_selection_part.h"
#ifdef SW_ENABLE_TERMINAL
#include "sw_widget_terminal.h"
#endif
#include "sw_widget_properties.h"
#include "sw_widget_steps.h"
#include "sw_view_widget.h"
#include "sw_widget_list_color.h"
#include "sw_window_utilities.h"
#include "sw_dialog_about.h"
#include "sw_dialog_select.h"
#include "sw_dialog_database_sets.h"
#include "sw_dialog_html.h"
#include "sw_dialog_render.h"
#include "sw_dialog_instructions.h"
#include "sw_dialog_image.h"
#include "sw_profile.h"
#include "sw_view.h"
#include "sw_project.h"
#include "sw_object_part.h"
#include "sw_object_camera.h"
#include "sw_group.h"
#include "sw_data_part.h"
#include "sw_library.h"
#include "sw_colors.h"
#include "sw_widget_preview.h"
#include "sw_model_history.h"
#include "sw_widget_spinner.h"

#if SW_ENABLE_GAMEPAD
#include <QtGamepad/QGamepad>
#endif

#define SW_TAB_LAYOUT_VERSION 0x0002

// use to restart the idle time
void swMainWindow::RestartIdleTimer()
{
	const int IdleTime = swGetPreferences().mTurntableIdleDuration;

	if (IdleTime > 0 && !mTurntableWidget && QApplication::applicationState() == Qt::ApplicationActive)
		mIdleTimer.start(IdleTime * 1000);
	else
		mIdleTimer.stop();
}

// use to show the turntable
void swMainWindow::StartTurntable()
{
	swModel* Model = GetCurrentTabModel();
	swView* ActiveView = GetActiveView();
	swVector3 Min, Max;

	if (mTurntableWidget || !Model || !ActiveView || QApplication::activeModalWidget() || QApplication::activePopupWidget() || QApplication::mouseButtons() != Qt::NoButton || !Model->GetVisiblePartsBoundingBox(Min, Max))
	{
		RestartIdleTimer();
		return;
	}

	mTurntableCenter = (Min + Max) * 0.5f;
	mTurntableRadius = qMax(swLength(Max - Min) * 0.5f, 10.0f);

	// axes in x y z order
	const swVector3 Axes[3] = { swVector3(1.0f, 0.0f, 0.0f), swVector3(0.0f, 1.0f, 0.0f), swVector3(0.0f, 0.0f, 1.0f) };
	const int AxisIndex = static_cast<int>(swGetPreferences().mTurntableAxis);
	mTurntableAxis = Axes[AxisIndex];
	mTurntableSide = Axes[(AxisIndex + 1) % 3];
	mTurntableFront = Axes[(AxisIndex + 2) % 3];

	// start from the active view side
	const swVector3 Direction = ActiveView->GetCamera()->GetSectionPosition(SW_CAMERA_SECTION_POSITION) - mTurntableCenter;
	mTurntableStartAngle = atan2f(swDot(Direction, mTurntableFront), swDot(Direction, mTurntableSide));

	swView* View = new swView(swViewType::Turntable, Model);
	View->SetCamera(View->GetCamera(), true);
	View->GetCamera()->SetProjection(swCameraProjection::Perspective);

	mTurntableWidget = new swViewWidget(nullptr, View);
	mTurntableWidget->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
	mTurntableWidget->setCursor(Qt::BlankCursor);
	mTurntableWidget->setGeometry(screen()->geometry());

	mIdleCursorPosition = QCursor::pos();
	mTurntableClock.start();
	UpdateTurntable();

	mTurntableWidget->showFullScreen();
	mTurntableTimer.start(16);
}

// use to close the turntable
bool swMainWindow::StopTurntable()
{
	if (!mTurntableWidget)
		return false;

	mTurntableTimer.stop();

	// input may still reach the turntable
	mTurntableWidget->hide();
	mTurntableWidget->deleteLater();
	mTurntableWidget = nullptr;

	activateWindow();
	RestartIdleTimer();

	return true;
}

// use to turn the turntable camera
void swMainWindow::UpdateTurntable()
{
	if (!mTurntableWidget)
		return;

	swView* View = mTurntableWidget->GetView();
	swCamera* Camera = View->GetCamera();

	// fit bounds in the narrower field
	const float Aspect = static_cast<float>(qMax(mTurntableWidget->width(), 1)) / qMax(mTurntableWidget->height(), 1);
	const float HalfHeight = Camera->m_fovy * 0.5f * SW_DEGREES_TO_RADIANS;
	const float HalfField = qMin(HalfHeight, atanf(tanf(HalfHeight) * Aspect));
	const float Distance = mTurntableRadius / sinf(HalfField);

	const float Turn = mTurntableClock.elapsed() / 1000.0f / qMax(swGetPreferences().mTurntableTurnTime, 1);
	const float Angle = mTurntableStartAngle + Turn * 2.0f * SW_PI;
	const float Latitude = 25.0f * SW_DEGREES_TO_RADIANS;
	const swVector3 Radial = mTurntableSide * cosf(Angle) + mTurntableFront * sinf(Angle);
	const swVector3 Position = mTurntableCenter + (Radial * cosf(Latitude) + mTurntableAxis * sinf(Latitude)) * Distance;

	// z stays upright
	const swVector3 Up = mTurntableAxis.z > 0.0f ? mTurntableAxis : swCross(mTurntableAxis, Radial);

	Camera->m_zFar = qMax(Camera->m_zFar, Distance + mTurntableRadius * 2.0f);
	Camera->SetViewpoint(Position, mTurntableCenter, Up);
	View->Redraw();
}

void swMainWindow::SetShadingMode(swShadingMode ShadingMode)
{
	swGetPreferences().mShadingMode = ShadingMode;
	swSetProfileShadingMode(ShadingMode);

	UpdateShadingMode();

	UpdatePartsRendering();
}

void swMainWindow::SetLightingStyle(swLightingStyle LightingStyle)
{
	swGetPreferences().mLightingStyle = LightingStyle;
	swSetProfileLightingStyle(LightingStyle);

	UpdateShadingMode();

	UpdatePartsRendering();
}

void swMainWindow::SetSelectionMode(swSelectionMode SelectionMode)
{
	mSelectionMode = SelectionMode;

	UpdateSelectionMode();
}

void swMainWindow::ToggleViewCube()
{
	swGetPreferences().mViewCubeEnabled = !swGetPreferences().mViewCubeEnabled;
	swSetProfileInteger(SW_PROFILE_VIEW_CUBE_ENABLED, swGetPreferences().mViewCubeEnabled);

	swView::UpdateAllViews();
}

void swMainWindow::ToggleAxisIcon()
{
	swGetPreferences().mDrawAxes = !swGetPreferences().mDrawAxes;
	swSetProfileInteger(SW_PROFILE_DRAW_AXES, swGetPreferences().mDrawAxes);

	swView::UpdateAllViews();
}

void swMainWindow::ToggleGrid()
{
	swGetPreferences().mGridEnabled = !swGetPreferences().mGridEnabled;
	swSetProfileInteger(SW_PROFILE_GRID_ENABLED, swGetPreferences().mGridEnabled);

	swView::UpdateAllViews();
}

void swMainWindow::ToggleLoadPartsBeforeShowing()
{
	swGetPreferences().mLoadPartsBeforeShowing = !swGetPreferences().mLoadPartsBeforeShowing;
	swSetProfileInteger(SW_PROFILE_LOAD_PARTS_BEFORE_SHOWING, swGetPreferences().mLoadPartsBeforeShowing);
}

void swMainWindow::SetHighlightRenderMode(swHighlightRenderMode HighlightRenderMode)
{
	swGetPreferences().mHighlightRenderMode = HighlightRenderMode;
	swSetProfileHighlightRenderMode(HighlightRenderMode);

	swView::UpdateAllViews();
}

void swMainWindow::SetSelectionOutlineWidth(int SelectionOutlineWidth)
{
	SelectionOutlineWidth = qBound(SW_SELECTION_OUTLINE_WIDTH_MINIMUM, SelectionOutlineWidth, SW_SELECTION_OUTLINE_WIDTH_MAXIMUM);

	swGetPreferences().mSelectionOutlineWidth = SelectionOutlineWidth;
	swSetProfileInteger(SW_PROFILE_SELECTION_OUTLINE_WIDTH, SelectionOutlineWidth);

	swView::UpdateAllViews();
}

void swMainWindow::ToggleAutomateEdgeColor()
{
	swGetPreferences().mAutomateEdgeColor = !swGetPreferences().mAutomateEdgeColor;
	swSetProfileInteger(SW_PROFILE_AUTOMATE_EDGE_COLOR, swGetPreferences().mAutomateEdgeColor);

	swGetPartsLibrary()->LoadColors();
	swView::UpdateAllViews();
}

void swMainWindow::SetStudStyle(swStudStyle StudStyle)
{
	swSetProfileStudStyle(StudStyle);
	swGetPartsLibrary()->UpdateStudStyleAndColors(StudStyle, swGetPreferences().mStudCylinderColorEnabled);

	swView::UpdateAllViews();
}

void swMainWindow::ShowStepViewDialog()
{
	swModel* ActiveModel = GetActiveModel();
	swView* ActiveView = GetActiveView();

	if (!ActiveModel || !ActiveView)
		return;

	const swStep Step = ActiveModel->GetCurrentStep();
	const std::map<swStep, swStepView>& StepViews = ActiveModel->GetProperties().mStepViews;
	const std::map<swStep, swStepView>::const_iterator Current = StepViews.find(Step);

	QDialog Dialog(this);
	Dialog.setWindowTitle(tr("Step %1 View").arg(Step));
	swSetInputPrompt(&Dialog);

	QVBoxLayout* DialogLayout = new QVBoxLayout(&Dialog);
	QFormLayout* Layout = new QFormLayout();
	DialogLayout->addLayout(Layout);

	// angles start from the model view

	QComboBox* ModeCombo = new QComboBox(&Dialog);
	ModeCombo->addItems({ tr("Absolute"), tr("Relative"), tr("Default") });
	ModeCombo->setToolTip(tr("How this step turns the view, saved as an MLCAD ROTSTEP line ending the step: absolute angles from the world zero (the front view) or relative angles from the home view, filled in from the model view, or default to go back to the home view for this and the next steps."));
	Layout->addRow(tr("Rotation"), ModeCombo);

	swRangeDoubleSpinBox* AngleEdits[3];
	const QString AxisNames[3] = { tr("X"), tr("Y"), tr("Z") };

	for (int Axis = 0; Axis < 3; Axis++)
	{
		AngleEdits[Axis] = new swRangeDoubleSpinBox(&Dialog);
		AngleEdits[Axis]->setRange(-360.0, 360.0);
		AngleEdits[Axis]->setDecimals(2);
		AngleEdits[Axis]->SetReference();
		Layout->addRow(AxisNames[Axis], AngleEdits[Axis]);
		swAddSpinBoxUnit(AngleEdits[Axis], tr("°"));
	}

	QDialogButtonBox* Buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &Dialog);
	DialogLayout->addWidget(Buttons);

	// combo rows to file modes

	const swStepViewMode ComboModes[3] = { swStepViewMode::Absolute, swStepViewMode::Relative, swStepViewMode::End };

	auto FillCurrentAngles = [ActiveView, ModeCombo, AngleEdits, ComboModes]()
	{
		// default takes no angles

		const bool HasAngles = ComboModes[ModeCombo->currentIndex()] != swStepViewMode::End;

		for (QDoubleSpinBox* AngleEdit : AngleEdits)
			AngleEdit->setEnabled(HasAngles);

		if (!HasAngles)
			return;

		const swVector3 Angles = ActiveView->GetStepViewAngles(ComboModes[ModeCombo->currentIndex()]);

		for (int Axis = 0; Axis < 3; Axis++)
			AngleEdits[Axis]->setValue(Angles[Axis]);
	};

	// older added views stay unless changed

	const bool HasView = Current != StepViews.end();
	const bool KeepsView = HasView && Current->second.Mode == swStepViewMode::Add;

	if (HasView && !KeepsView)
	{
		ModeCombo->setCurrentIndex(Current->second.Mode == swStepViewMode::End ? 2 : Current->second.Mode == swStepViewMode::Relative ? 1 : 0);

		for (int Axis = 0; Axis < 3; Axis++)
			AngleEdits[Axis]->setValue(Current->second.Angles[Axis]);

		for (QDoubleSpinBox* AngleEdit : AngleEdits)
			AngleEdit->setEnabled(Current->second.Mode != swStepViewMode::End);
	}
	else
		FillCurrentAngles();

	bool ViewEdited = false;

	connect(ModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &Dialog, [&ViewEdited, FillCurrentAngles]()
	{
		ViewEdited = true;
		FillCurrentAngles();
	});

	for (QDoubleSpinBox* AngleEdit : AngleEdits)
		connect(AngleEdit, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &Dialog, [&ViewEdited]()
		{
			ViewEdited = true;
		});
	connect(Buttons, &QDialogButtonBox::accepted, &Dialog, &QDialog::accept);
	connect(Buttons, &QDialogButtonBox::rejected, &Dialog, &QDialog::reject);

	if (Dialog.exec() != QDialog::Accepted || (KeepsView && !ViewEdited))
		return;

	swStepView StepView;
	StepView.Mode = ComboModes[ModeCombo->currentIndex()];

	if (StepView.Mode != swStepViewMode::End)
		StepView.Angles = swVector3(AngleEdits[0]->value(), AngleEdits[1]->value(), AngleEdits[2]->value());

	ActiveModel->SetStepView(Step, StepView);
}

void swMainWindow::ToggleFadePreviousSteps()
{
	swGetPreferences().mFadeSteps = !swGetPreferences().mFadeSteps;
	swSetProfileInteger(SW_PROFILE_FADE_STEPS, swGetPreferences().mFadeSteps);

	swView::UpdateAllViews();
}

void swMainWindow::ToggleEdgeLines(swRenderTarget Target)
{
	swPreferences& Preferences = swGetPreferences();

	if (Target == swRenderTarget::ModelView)
	{
		Preferences.mDrawEdgeLines = !Preferences.mDrawEdgeLines;
		swSetProfileInteger(SW_PROFILE_DRAW_EDGE_LINES, Preferences.mDrawEdgeLines);
	}
	else
	{
		swTargetRenderSettings& TargetSettings = Preferences.GetTargetRenderSettings(Target);

		// stop following the model view
		TargetSettings.Settings = Preferences.GetRenderSettings(Target);
		TargetSettings.Settings.DrawEdgeLines = !TargetSettings.Settings.DrawEdgeLines;
		TargetSettings.SyncRendering = false;
		Preferences.SaveRenderTarget(Target);
	}

	UpdatePartsRendering();
}

void swMainWindow::ToggleConditionalLines(swRenderTarget Target)
{
	swPreferences& Preferences = swGetPreferences();

	if (Target == swRenderTarget::ModelView)
	{
		Preferences.mDrawConditionalLines = !Preferences.mDrawConditionalLines;
		swSetProfileInteger(SW_PROFILE_DRAW_CONDITIONAL_LINES, Preferences.mDrawConditionalLines);
	}
	else
	{
		swTargetRenderSettings& TargetSettings = Preferences.GetTargetRenderSettings(Target);

		TargetSettings.Settings = Preferences.GetRenderSettings(Target);
		TargetSettings.Settings.DrawConditionalLines = !TargetSettings.Settings.DrawConditionalLines;
		TargetSettings.SyncRendering = false;
		Preferences.SaveRenderTarget(Target);
	}

	UpdatePartsRendering();
}

void swMainWindow::ToggleSyncRendering(swRenderTarget Target)
{
	swPreferences& Preferences = swGetPreferences();
	swTargetRenderSettings& TargetSettings = Preferences.GetTargetRenderSettings(Target);

	TargetSettings.SyncRendering = !TargetSettings.SyncRendering;
	Preferences.SaveRenderTarget(Target);

	UpdatePartsRendering();
}

void swMainWindow::SetTargetShadingMode(swRenderTarget Target, swShadingMode ShadingMode)
{
	swPreferences& Preferences = swGetPreferences();
	swTargetRenderSettings& TargetSettings = Preferences.GetTargetRenderSettings(Target);

	TargetSettings.Settings = Preferences.GetRenderSettings(Target);
	TargetSettings.Settings.ShadingMode = ShadingMode;
	TargetSettings.SyncRendering = false;
	Preferences.SaveRenderTarget(Target);

	UpdatePartsRendering();
}

QAction* swMainWindow::AddMenuCommand(QMenu* Menu, const QString& Text, swCommandId CommandId, bool Checked)
{
	// entries run the matching command
	QAction* Action = Menu->addAction(Text, this, [this, CommandId]()
	{
		HandleCommand(CommandId);
	});

	Action->setCheckable(true);
	Action->setChecked(Checked);
	Action->setShortcut(mActions[CommandId]->shortcut());
	Action->setShortcutContext(Qt::WidgetShortcut);

	return Action;
}

void swMainWindow::AddRenderTargetActions(QMenu* Menu, swRenderTarget Target)
{
	struct swRenderTargetCommands
	{
		swCommandId SyncRendering;
		swCommandId Wireframe;
		swCommandId Flat;
		swCommandId DefaultLights;
		swCommandId EdgeLines;
		swCommandId ConditionalLines;
	};

	// model view commands by default
	swRenderTargetCommands Commands = { SW_COMMAND_COUNT, SW_VIEW_SHADING_WIREFRAME, SW_VIEW_SHADING_FLAT, SW_VIEW_SHADING_DEFAULT_LIGHTS, SW_VIEW_TOGGLE_EDGE_LINES, SW_VIEW_TOGGLE_CONDITIONAL_LINES };

	switch (Target)
	{
	case swRenderTarget::ModelView:
		break;

	case swRenderTarget::Preview:
		Commands = { SW_VIEW_TOGGLE_PREVIEW_SYNCHRONIZED_RENDERING, SW_VIEW_PREVIEW_SHADING_WIREFRAME, SW_VIEW_PREVIEW_SHADING_FLAT, SW_VIEW_PREVIEW_SHADING_DEFAULT_LIGHTS, SW_VIEW_TOGGLE_PREVIEW_EDGE_LINES, SW_VIEW_TOGGLE_PREVIEW_CONDITIONAL_LINES };
		break;

	case swRenderTarget::MinifigureBuilder:
		Commands = { SW_VIEW_TOGGLE_MINIFIGURE_BUILDER_SYNCHRONIZED_RENDERING, SW_VIEW_MINIFIGURE_BUILDER_SHADING_WIREFRAME, SW_VIEW_MINIFIGURE_BUILDER_SHADING_FLAT, SW_VIEW_MINIFIGURE_BUILDER_SHADING_DEFAULT_LIGHTS, SW_VIEW_TOGGLE_MINIFIGURE_BUILDER_EDGE_LINES, SW_VIEW_TOGGLE_MINIFIGURE_BUILDER_CONDITIONAL_LINES };
		break;

	case swRenderTarget::Parts:
		Commands = { SW_VIEW_TOGGLE_PARTS_SYNCHRONIZED_RENDERING, SW_VIEW_PARTS_SHADING_WIREFRAME, SW_VIEW_PARTS_SHADING_FLAT, SW_VIEW_PARTS_SHADING_DEFAULT_LIGHTS, SW_VIEW_TOGGLE_PARTS_EDGE_LINES, SW_VIEW_TOGGLE_PARTS_CONDITIONAL_LINES };
		break;
	}

	const swPreferences& Preferences = swGetPreferences();
	const swRenderSettings RenderSettings = Preferences.GetRenderSettings(Target);

	// model views follow nothing
	if (Target != swRenderTarget::ModelView)
		AddMenuCommand(Menu, tr("Use Model View Settings"), Commands.SyncRendering, Preferences.GetTargetRenderSettings(Target).SyncRendering);

	QMenu* ShadingMenu = Menu->addMenu(tr("Shading"));
	QActionGroup* ShadingGroup = new QActionGroup(ShadingMenu);
	ShadingGroup->addAction(AddMenuCommand(ShadingMenu, tr("Default Lights"), Commands.DefaultLights, RenderSettings.ShadingMode == swShadingMode::DefaultLights));
	ShadingGroup->addAction(AddMenuCommand(ShadingMenu, tr("Flat Shading"), Commands.Flat, RenderSettings.ShadingMode == swShadingMode::Flat));
	ShadingGroup->addAction(AddMenuCommand(ShadingMenu, tr("Wireframe"), Commands.Wireframe, RenderSettings.ShadingMode == swShadingMode::Wireframe));
	ShadingMenu->addSeparator();

	// lighting style is shared
	const char* const LightingNames[] = { QT_TR_NOOP("Standard Lighting"), QT_TR_NOOP("Studio Lighting"), QT_TR_NOOP("Matte Lighting"), QT_TR_NOOP("Toon Lighting") };
	QActionGroup* LightingGroup = new QActionGroup(ShadingMenu);

	for (swLightingStyle LightingStyle : LightingStyleMenuOrder)
	{
		const int StyleIndex = static_cast<int>(LightingStyle);
		LightingGroup->addAction(AddMenuCommand(ShadingMenu, tr(LightingNames[StyleIndex]), static_cast<swCommandId>(SW_VIEW_LIGHTING_FIRST + StyleIndex), Preferences.mLightingStyle == LightingStyle));
	}

	AddMenuCommand(Menu, tr("Edge Lines"), Commands.EdgeLines, RenderSettings.DrawEdgeLines);
	AddMenuCommand(Menu, tr("Conditional Lines"), Commands.ConditionalLines, RenderSettings.DrawConditionalLines);
}

void swMainWindow::ModelViewOptionsMenuAboutToShow()
{
	QMenu* Menu = qobject_cast<QMenu*>(sender());
	Menu->clear();

	const swPreferences& Preferences = swGetPreferences();

	QMenu* StepsMenu = Menu->addMenu(tr("Steps and Highlighting"));
	AddMenuCommand(StepsMenu, tr("Highlight New Parts"), SW_VIEW_TOGGLE_HIGHLIGHT_NEW_PARTS, Preferences.mHighlightNewParts);
	AddMenuCommand(StepsMenu, tr("Fade Previous Steps"), SW_VIEW_FADE_PREVIOUS_STEPS, Preferences.mFadeSteps);
	AddMenuCommand(StepsMenu, tr("Fade on Edit"), SW_VIEW_TOGGLE_FADE_ON_EDIT, Preferences.mFadeInline);
	AddMenuCommand(StepsMenu, tr("Fade on Joint Set"), SW_VIEW_TOGGLE_FADE_ON_JOINT_SET, Preferences.mFadeJoint);

	// moving fades only with joint set fading
	AddMenuCommand(StepsMenu, tr("Fade on Joint Move and Rotate"), SW_VIEW_TOGGLE_FADE_ON_JOINT_MOVE, Preferences.mFadeJointMoving)->setEnabled(Preferences.mFadeJoint);
	AddMenuCommand(StepsMenu, tr("Submodel Hover Outline"), SW_VIEW_TOGGLE_HOVER_OUTLINE, Preferences.mHoverOutline);

	QMenu* GridMenu = Menu->addMenu(tr("Grid"));
	AddMenuCommand(GridMenu, tr("All Grids"), SW_VIEW_GRID_TOGGLE_ALL, Preferences.mGridEnabled && Preferences.mDrawGridHeightXZ && Preferences.mDrawGridHeightYZ);
	GridMenu->addSeparator();
	AddMenuCommand(GridMenu, tr("Base Grid"), SW_VIEW_TOGGLE_GRID, Preferences.mGridEnabled);
	AddMenuCommand(GridMenu, tr("XZ Height Grid"), SW_VIEW_GRID_TOGGLE_HEIGHT_XZ, Preferences.mDrawGridHeightXZ);
	AddMenuCommand(GridMenu, tr("YZ Height Grid"), SW_VIEW_GRID_TOGGLE_HEIGHT_YZ, Preferences.mDrawGridHeightYZ);
	AddMenuCommand(GridMenu, tr("Height Grids Behind Model"), SW_VIEW_GRID_TOGGLE_HEIGHT_BEHIND, Preferences.mGridHeightBehindModel);
	GridMenu->addSeparator();
	AddMenuCommand(GridMenu, tr("X Axis Line"), SW_VIEW_GRID_TOGGLE_AXIS_X, Preferences.mDrawGridAxisX);
	AddMenuCommand(GridMenu, tr("Y Axis Line"), SW_VIEW_GRID_TOGGLE_AXIS_Y, Preferences.mDrawGridAxisY);
	AddMenuCommand(GridMenu, tr("Z Axis Line"), SW_VIEW_GRID_TOGGLE_AXIS_Z, Preferences.mDrawGridAxisZ);

	Menu->addSeparator();

	// editing, in preferences order
	AddMenuCommand(Menu, tr("Insert First Part at Origin"), SW_PART_TOGGLE_FIRST_AT_ORIGIN, Preferences.mFirstPartAtOrigin);
	AddMenuCommand(Menu, tr("Part Connections"), SW_EDIT_TOGGLE_SHADOW_LIBRARY, Preferences.mShadowLibraryEnabled)->setEnabled(swShadowLibrary::IsLoaded());
	AddMenuCommand(Menu, tr("Connection Points"), SW_VIEW_TOGGLE_CONNECTION_POINTS, Preferences.mConnectionPoints)->setEnabled(Preferences.mShadowLibraryEnabled);

	QMenu* ConnectionSideMenu = Menu->addMenu(tr("Connection Side"));
	ConnectionSideMenu->setEnabled(Preferences.mShadowLibraryEnabled && Preferences.mConnectionSnap);

	for (int CommandIndex = SW_EDIT_SNAP_CONNECTION_SIDE_GRAB_AND_POINTER; CommandIndex <= SW_EDIT_SNAP_CONNECTION_SIDE_FRONT_ONLY; CommandIndex++)
		AddMenuCommand(ConnectionSideMenu, qApp->translate("Menu", gCommands[CommandIndex].MenuName), static_cast<swCommandId>(CommandIndex), Preferences.mConnectionSide == CommandIndex - SW_EDIT_SNAP_CONNECTION_SIDE_GRAB_AND_POINTER);

	Menu->addSeparator();

	AddMenuCommand(Menu, tr("View Cube"), SW_VIEW_TOGGLE_VIEW_CUBE, Preferences.mViewCubeEnabled);
	AddMenuCommand(Menu, tr("Axis Icon"), SW_VIEW_TOGGLE_AXIS_ICON, Preferences.mDrawAxes);

	Menu->addSeparator();

	AddRenderTargetActions(Menu, swRenderTarget::ModelView);
	AddMenuCommand(Menu, tr("Mesh Detail Control"), SW_VIEW_TOGGLE_MESH_LOD, Preferences.mAllowLOD);
}

void swMainWindow::TogglePreviewViewCube()
{
	swGetPreferences().mPreviewViewCubeEnabled = !swGetPreferences().mPreviewViewCubeEnabled;
	swSetProfileInteger(SW_PROFILE_PREVIEW_VIEW_CUBE_ENABLED, swGetPreferences().mPreviewViewCubeEnabled);

	swView::UpdateAllViews();
}

void swMainWindow::TogglePreviewAxisIcon()
{
	swGetPreferences().mDrawPreviewAxis = !swGetPreferences().mDrawPreviewAxis;
	swSetProfileInteger(SW_PROFILE_PREVIEW_DRAW_AXES, swGetPreferences().mDrawPreviewAxis);

	swView::UpdateAllViews();
}

void swMainWindow::UpdatePartsRendering()
{
	swView::UpdateAllViews();

	if (mPartSelectionWidget)
		mPartSelectionWidget->UpdateThumbnails();
}

QByteArray swMainWindow::GetTabLayout()
{
	QByteArray TabLayoutData;
	QDataStream DataStream(&TabLayoutData, QIODevice::WriteOnly);

	DataStream << (quint32)SW_TAB_LAYOUT_VERSION;
	qint32 NumTabs = mModelTabWidget->count();
	DataStream << NumTabs;
	DataStream << ((swModelTabWidget*)mModelTabWidget->currentWidget())->GetModel()->GetProperties().mFileName;

	for (int TabIdx = 0; TabIdx < NumTabs; TabIdx++)
	{
		swModelTabWidget* TabWidget = (swModelTabWidget*)mModelTabWidget->widget(TabIdx);

		DataStream << TabWidget->GetModel()->GetProperties().mFileName;

		std::function<void (QWidget*)> SaveWidget = [&DataStream, &SaveWidget, &TabWidget](QWidget* Widget)
		{
			if (Widget->metaObject() == &swViewWidget::staticMetaObject)
			{
				swView* CurrentView = ((swViewWidget*)Widget)->GetView();

				DataStream << (qint32)0;
				DataStream << (qint32)(TabWidget->GetActiveView() == CurrentView ? 1 : 0);

				const swCamera* Camera = CurrentView->GetCamera();

				// refit views still on their fit
				if (CurrentView->IsFitted())
				{
					DataStream << (qint32)2;
					DataStream << Camera->m_fovy;
					DataStream << Camera->m_zNear;
					DataStream << Camera->m_zFar;
				}
				else if (Camera->IsSimple())
				{
					DataStream << (qint32)0;
					DataStream << Camera->m_fovy;
					DataStream << Camera->m_zNear;
					DataStream << Camera->m_zFar;
					DataStream << Camera->mPosition;
					DataStream << Camera->mTargetPosition;
					DataStream << Camera->mUpVector;
				}
				else
				{
					DataStream << (qint32)1;
					DataStream << Camera->GetName();
				}
			}
			else
			{
				QSplitter* Splitter = (QSplitter*)Widget;

				DataStream << (qint32)(Splitter->orientation() == Qt::Horizontal ? 1 : 2);
				DataStream << Splitter->sizes();

				SaveWidget(Splitter->widget(0));
				SaveWidget(Splitter->widget(1));
			}
		};

		QLayout* TabLayout = TabWidget->layout();
		SaveWidget(TabLayout->itemAt(0)->widget());
	}

	return TabLayoutData;
}

void swMainWindow::RestoreTabLayout(const QByteArray& TabLayout)
{
	if (TabLayout.isEmpty())
		return;

	QDataStream DataStream(TabLayout);

	quint32 Version;
	DataStream >> Version;

	if (Version != SW_TAB_LAYOUT_VERSION)
		return;

	qint32 NumTabs;
	DataStream >> NumTabs;
	QString CurrentTabName;
	DataStream >> CurrentTabName;

	RemoveAllModelTabs();

	for (int TabIdx = 0; TabIdx < NumTabs; TabIdx++)
	{
		QString ModelName;
		DataStream >> ModelName;

		swModel* Model = swGetActiveProject()->GetModel(ModelName);
		swModelTabWidget* TabWidget = nullptr;

		if (Model)
		{
			SetCurrentModelTab(Model, false);
			TabWidget = (swModelTabWidget*)mModelTabWidget->widget(mModelTabWidget->count() - 1);
		}

		QWidget* ActiveWidget = nullptr;

		std::function<void(QWidget*)> LoadWidget = [&DataStream, &LoadWidget, &ActiveWidget, this](QWidget* ParentWidget)
		{
			qint32 WidgetType;
			DataStream >> WidgetType;

			if (WidgetType == 0)
			{
				qint32 IsActive;
				DataStream >> IsActive;

				if (IsActive)
					ActiveWidget = ParentWidget;

				qint32 CameraType;
				DataStream >> CameraType;

				swView* CurrentView = nullptr;

				if (ParentWidget)
					CurrentView = ((swViewWidget*)ParentWidget)->GetView();

				if (CameraType == 0)
				{
					float FoV, ZNear, ZFar;
					swVector3 Position, TargetPosition, UpVector;

					DataStream >> FoV;
					DataStream >> ZNear;
					DataStream >> ZFar;
					DataStream >> Position;
					DataStream >> TargetPosition;
					DataStream >> UpVector;

					if (CurrentView)
					{
						swCamera* Camera = CurrentView->GetCamera();
						if (!std::isnan(FoV))
							Camera->m_fovy = FoV;
						if (!std::isnan(ZNear))
							Camera->m_zNear = ZNear;
						if (!std::isnan(ZFar))
							Camera->m_zFar = ZFar;
						if (!Position.IsNan() && !TargetPosition.IsNan() && !UpVector.IsNan())
						{
							Camera->SetPosition(Position, 1, false);
							Camera->SetTargetPosition(TargetPosition, 1, false);
							Camera->SetUpVector(UpVector, 1, false);
						}
						Camera->UpdatePosition(1);
						Camera->ExpandFarPlane(CurrentView->GetModel()->GetPartsBoundingBoxPoints(swGeometryBoundsMode::IncludeFallback));
					}
				}
				else if (CameraType == 2)
				{
					float FoV, ZNear, ZFar;

					DataStream >> FoV;
					DataStream >> ZNear;
					DataStream >> ZFar;

					if (CurrentView && CurrentView->GetCamera()->IsSimple())
					{
						swCamera* Camera = CurrentView->GetCamera();
						if (!std::isnan(FoV))
							Camera->m_fovy = FoV;
						if (!std::isnan(ZNear))
							Camera->m_zNear = ZNear;
						if (!std::isnan(ZFar))
							Camera->m_zFar = ZFar;
						CurrentView->ZoomExtents(swGeometryBoundsMode::IncludeFallback, true);
					}
				}
				else
				{
					QByteArray CameraName;
					DataStream >> CameraName;

					if (CurrentView)
						CurrentView->SetCamera(CameraName);
				}
			}
			else
			{
				QList<int> Sizes;
				DataStream >> Sizes;

				if (ParentWidget)
				{
					ParentWidget->setFocus();

					if (WidgetType == 1)
						SplitVertical();
					else
						SplitHorizontal();

					QSplitter* Splitter = (QSplitter*)ParentWidget->parentWidget();
					Splitter->setSizes(Sizes);

					LoadWidget(Splitter->widget(0));
					LoadWidget(Splitter->widget(1));
				}
				else
				{
					LoadWidget(nullptr);
					LoadWidget(nullptr);
				}
			}
		};

		LoadWidget(TabWidget ? TabWidget->layout()->itemAt(0)->widget() : nullptr);

		if (ActiveWidget && TabWidget)
			ActiveWidget->setFocus();
	}

	if (!mModelTabWidget->count())
		swGetActiveProject()->SetActiveModel(0, true);
	else
		swGetActiveProject()->SetActiveModel(CurrentTabName, true);
}

void swMainWindow::RemoveAllModelTabs()
{
	while (mModelTabWidget->count())
		delete mModelTabWidget->widget(0);
}

void swMainWindow::CloseCurrentModelTab()
{
	if (mModelTabWidget->count() > 1)
		delete mModelTabWidget->currentWidget();
	else
		NewProject();
}

// use to size a new view first
void swMainWindow::LayoutNewView(QWidget* TabWidget, swViewWidget* ViewWidget)
{
	QStackedWidget* TabStack = mModelTabWidget->findChild<QStackedWidget*>(QString(), Qt::FindDirectChildrenOnly);

	if (TabStack)
		TabWidget->setGeometry(TabStack->rect());

	TabWidget->layout()->activate();

	const float Scale = ViewWidget->GetDeviceScale();
	ViewWidget->GetView()->SetSize(ViewWidget->width() * Scale, ViewWidget->height() * Scale);
}

void swMainWindow::SetCurrentModelTab(swModel* Model, bool AdjustFarPlane)
{
	for (int TabIdx = 0; TabIdx < mModelTabWidget->count(); TabIdx++)
	{
		swModelTabWidget* TabWidget = (swModelTabWidget*)mModelTabWidget->widget(TabIdx);

		if (TabWidget->GetModel() == Model)
		{
			mModelTabWidget->setCurrentIndex(TabIdx);
			return;
		}
	}

	swModelTabWidget* TabWidget = new swModelTabWidget(Model);
	mModelTabWidget->addTab(TabWidget, Model->GetProperties().mFileName);

	// close button is the right end of the tab
	QTabBar* TabBar = mModelTabWidget->tabBar();

	QToolButton* CloseButton = swCreateTabCloseButton(TabBar);
	CloseButton->setToolTip(tr("Close this model tab."));
	CloseButton->setAccessibleName(tr("Close Model Tab"));
	CloseButton->setWhatsThis(tr("<p><b>Close Model Tab</b></p><p>Close this tab. The model stays in the file; open it again from the Models menu.</p>"));
	TabBar->setTabButton(TabBar->count() - 1, QTabBar::RightSide, CloseButton);

	connect(CloseButton, &QToolButton::clicked, this, [TabBar, CloseButton]()
	{
		for (int TabIdx = 0; TabIdx < TabBar->count(); TabIdx++)
			if (TabBar->tabButton(TabIdx, QTabBar::RightSide) == CloseButton)
				emit TabBar->tabCloseRequested(TabIdx);
	});

	QVBoxLayout* CentralLayout = new QVBoxLayout(TabWidget);
	CentralLayout->setContentsMargins(0, 0, 0, 0);

	swView* NewView = CreateView(Model);
	swViewWidget* ViewWidget = new swViewWidget(TabWidget, NewView);
	CentralLayout->addWidget(ViewWidget);

	mModelTabWidget->setCurrentWidget(TabWidget);

	ViewWidget->show();
	ViewWidget->setFocus();
	LayoutNewView(TabWidget, ViewWidget);
	NewView->ZoomExtents(swGeometryBoundsMode::IncludeFallback, AdjustFarPlane);
}

void swMainWindow::AddView(swView* View)
{
	swModelTabWidget* TabWidget = GetTabWidgetForModel(View->GetModel());

	if (!TabWidget)
		return;

	if (!TabWidget->GetActiveView())
		TabWidget->SetActiveView(View);
}

void swMainWindow::RemoveView(swView* View)
{
	swModelTabWidget* TabWidget = GetTabForView(View);

	if (TabWidget)
		TabWidget->RemoveView(View);
}

void swMainWindow::SetActiveView(swView* ActiveView)
{
	swModelTabWidget* TabWidget = GetTabForView(ActiveView);

	if (!TabWidget)
		return;

	swView* CurrentActiveView = TabWidget->GetActiveView();

	if (CurrentActiveView == ActiveView)
		return;

	if (CurrentActiveView)
		CurrentActiveView->SetTopSubmodelActive();

	TabWidget->SetActiveView(ActiveView);
}

void swMainWindow::SetTool(swTool Tool)
{
	mTool = Tool;

	// another tool ends a joint pick

	swModel* ActiveModel = GetActiveModel();

	if (ActiveModel && Tool != swTool::Joints)
		ActiveModel->SetJointPick(false);

	QAction* Action = mActions[SW_EDIT_ACTION_FIRST + static_cast<int>(mTool)];

	if (Action)
		Action->setChecked(true);

	swView::UpdateAllViews();
}

void swMainWindow::SplitView(Qt::Orientation Orientation)
{
	// active view, focus may be elsewhere

	swView* ActiveView = GetActiveView();
	QWidget* Focus = ActiveView ? ActiveView->GetWidget() : nullptr;

	if (!Focus)
		return;

	QWidget* Parent = Focus->parentWidget();
	QSplitter* Splitter;
	QList<int> Sizes;

	if (Parent->metaObject() == &swModelTabWidget::staticMetaObject)
	{
		Splitter = new QSplitter(Orientation, Parent);
		Parent->layout()->addWidget(Splitter);
		Splitter->addWidget(Focus);
		Splitter->addWidget(new swViewWidget(mModelTabWidget->currentWidget(), CreateView(GetCurrentTabModel())));
	}
	else
	{
		QSplitter* ParentSplitter = (QSplitter*)Parent;
		Sizes = ParentSplitter->sizes();
		int FocusIndex = ParentSplitter->indexOf(Focus);

		Splitter = new QSplitter(Orientation, Parent);
		ParentSplitter->insertWidget(FocusIndex, Splitter);
		Splitter->addWidget(Focus);
		Splitter->addWidget(new swViewWidget(mModelTabWidget->currentWidget(), CreateView(GetCurrentTabModel())));

		ParentSplitter->setSizes(Sizes);
	}

	Sizes.clear();
	Sizes.append(10);
	Sizes.append(10);
	Splitter->setSizes(Sizes);
	Focus->setFocus();
}

void swMainWindow::SplitHorizontal()
{
	SplitView(Qt::Vertical);
}

void swMainWindow::SplitVertical()
{
	SplitView(Qt::Horizontal);
}

void swMainWindow::RemoveActiveView()
{
	// active view, focus may be elsewhere

	swView* ActiveView = GetActiveView();
	QWidget* Focus = ActiveView ? ActiveView->GetWidget() : nullptr;

	if (!Focus)
		return;

	QWidget* Parent = Focus->parentWidget();

	if (Parent->metaObject() == &swModelTabWidget::staticMetaObject)
		return;

	QWidget* ParentParentWidget = Parent->parentWidget();
	QSplitter* ParentSplitter = (QSplitter*)Parent;
	int FocusIndex = ParentSplitter->indexOf(Focus);
	QWidget* OtherWidget = ParentSplitter->widget(!FocusIndex);

	if (ParentParentWidget->metaObject() == &swModelTabWidget::staticMetaObject)
	{
		QLayout* CentralLayout = ParentParentWidget->layout();

		CentralLayout->addWidget(OtherWidget);
		CentralLayout->removeWidget(Parent);
	}
	else
	{
		QSplitter* ParentParentSplitter = (QSplitter*)ParentParentWidget;
		QList<int> Sizes = ParentParentSplitter->sizes();

		int ParentIndex = ParentParentSplitter->indexOf(Parent);
		Parent->setParent(nullptr);
		ParentParentSplitter->insertWidget(ParentIndex, OtherWidget);

		ParentParentSplitter->setSizes(Sizes);
	}

	Parent->deleteLater();

	if (OtherWidget->metaObject() != &swViewWidget::staticMetaObject)
	{
		swModelTabWidget* TabWidget = (swModelTabWidget*)mModelTabWidget->currentWidget();

		if (TabWidget)
			OtherWidget = TabWidget->GetAnyViewWidget();
	}

	OtherWidget->setFocus();
}

void swMainWindow::ResetViews()
{
	swModelTabWidget* TabWidget = (swModelTabWidget*)mModelTabWidget->currentWidget();

	if (!TabWidget)
		return;

	QLayout* TabLayout = TabWidget->layout();
	QWidget* TopWidget = TabLayout->itemAt(0)->widget();
	TopWidget->hide();
	TopWidget->deleteLater();

	swView* NewView = CreateView(TabWidget->GetModel());
	swViewWidget* ViewWidget = new swViewWidget(TabWidget, NewView);
	TabLayout->addWidget(ViewWidget);

	ViewWidget->show();
	ViewWidget->setFocus();
	LayoutNewView(TabWidget, ViewWidget);
	NewView->ZoomExtents(swGeometryBoundsMode::IncludeFallback, true);
}
