#include "sw_global.h"
#include "sw_window_main.h"
#include "sw_widget_explode.h"
#include "sw_widget_joints.h"
#include "sw_widget_keyframes.h"
#include "sw_widget_builder_minifigure.h"
#include "sw_widget_spin_box_double.h"
#include "sw_widget_selection_part.h"
#ifdef SW_ENABLE_TERMINAL
#include "sw_widget_terminal.h"
#endif
#include "sw_widget_properties.h"
#include "sw_widget_steps.h"
#include "sw_view_widget.h"
#include "sw_widget_list_color.h"
#include "sw_widget_label_elided.h"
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

void swMainWindow::CreateWidgets()
{
	setAcceptDrops(true);
	setWindowIcon(QIcon(":/resources/studworx.png"));
	setWindowFilePath(QString());

	CreateActions();
	CreateToolBars();
	CreateMenus();
	CreateStatusBar();

	mModelTabWidget = new QTabWidget();
	mModelTabWidget->tabBar()->installEventFilter(this);
	qApp->installEventFilter(this);
	mModelTabWidget->tabBar()->setMovable(true);
	mModelTabWidget->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
	setCentralWidget(mModelTabWidget);

	// outline both tabs and view
	const int TabHeight = swGetPanelButtonSize().height();
	const int TitleBarHeight = mModelTabWidget->fontMetrics().height() + 2 * style()->pixelMetric(QStyle::PM_DockWidgetTitleMargin);
	const int TabMargin = qMax((TitleBarHeight - TabHeight) / 2, 2);

	mModelTabWidget->setStyleSheet(QString(
		"QTabWidget::pane { border: 1px solid palette(mid); }"
		"QTabBar::tab { border: 1px solid %3; border-radius: 3px; padding: 0px 0px 0px 8px; min-height: %1px; margin: %2px 2px %4px 0px; }"
		"QTabBar::tab:selected { background: palette(button); }"
		"QTabBar::tab:!selected { background: palette(window); }").arg(TabHeight - 4).arg(TabMargin + 1).arg(swGetButtonOutlineColor(mModelTabWidget->palette()).name()).arg(TabMargin - 1));

	swSetupTabScrollButtons(mModelTabWidget->tabBar());

	// options button lines up with the tabs
	QWidget* ModelViewCorner = new QWidget(mModelTabWidget);
	QHBoxLayout* ModelViewCornerLayout = new QHBoxLayout(ModelViewCorner);
	ModelViewCornerLayout->setContentsMargins(2, TabMargin, TabMargin, TabMargin);

	QToolButton* ModelViewOptionsButton = new QToolButton(ModelViewCorner);
	ModelViewOptionsButton->setIcon(swCreatePaintedIcon(swPaintedIcon::Gear));
	ModelViewOptionsButton->setToolTip(tr("Configure the model view display and rendering."));
	ModelViewOptionsButton->setAccessibleName(tr("Model View Options"));
	ModelViewOptionsButton->setPopupMode(QToolButton::InstantPopup);
	swSetupPanelButton(ModelViewOptionsButton);
	ModelViewCornerLayout->addWidget(ModelViewOptionsButton, 0, Qt::AlignVCenter);

	QMenu* ModelViewOptionsMenu = new QMenu(ModelViewOptionsButton);
	ModelViewOptionsButton->setMenu(ModelViewOptionsMenu);
	mModelTabWidget->setCornerWidget(ModelViewCorner, Qt::TopRightCorner);

	connect(ModelViewOptionsMenu, &QMenu::aboutToShow, this, &swMainWindow::ModelViewOptionsMenuAboutToShow);

	connect(mModelTabWidget->tabBar(), &QTabBar::tabCloseRequested, this, &swMainWindow::ModelTabClosed);
	connect(mModelTabWidget->tabBar(), &QTabBar::customContextMenuRequested, this, &swMainWindow::ModelTabContextMenuRequested);
	connect(mModelTabWidget, &QTabWidget::currentChanged, this, &swMainWindow::ModelTabChanged);

	connect(QApplication::clipboard(), &QClipboard::dataChanged, this, &swMainWindow::ClipboardChanged);
	ClipboardChanged();

	QSettings Settings;
	Settings.beginGroup("MainWindow");
	resize(QSize(800, 600));
	move(QPoint(200, 200));
	restoreGeometry(Settings.value("Geometry").toByteArray());
	const QByteArray State = Settings.value("State").toByteArray();

	// squeezable before the saved heights come back
	for (QDockWidget* DockWidget : findChildren<QDockWidget*>(QString(), Qt::FindDirectChildrenOnly))
		swFitFloatingDock(DockWidget);

	restoreState(State);
	mRestoreState = State;
	swKeepFittedDocks(this);

	// new keyframes panel goes under the terminal

	QByteArray KeyframesName;

	for (QChar Character : QString(mKeyframesToolBar->objectName()))
		KeyframesName.append('\0').append(Character.toLatin1());

	if (mTerminalToolBar && !State.contains(KeyframesName) && dockWidgetArea(mTerminalToolBar) == Qt::BottomDockWidgetArea && !mTerminalToolBar->isFloating())
		splitDockWidget(mTerminalToolBar, mKeyframesToolBar, Qt::Vertical);

	mActions[SW_VIEW_LOCK_INTERFACE]->setChecked(Settings.value("LockInterface", false).toBool());
	SetInterfaceLocked(mActions[SW_VIEW_LOCK_INTERFACE]->isChecked());
	mPartSelectionWidget->LoadState(Settings);
	Settings.endGroup();
}

void swMainWindow::CreateActions()
{
	for (int CommandIdx = 0; CommandIdx < SW_COMMAND_COUNT; CommandIdx++)
	{
		QAction* Action = new QAction(qApp->translate("Menu", gCommands[CommandIdx].MenuName), this);
		Action->setStatusTip(qApp->translate("Status", gCommands[CommandIdx].StatusText));
		if (gCommands[CommandIdx].WhatsThis[0])
			Action->setWhatsThis(qApp->translate("WhatsThis", gCommands[CommandIdx].WhatsThis));
		else if (gCommands[CommandIdx].StatusText[0])
		{
			// menu name and status text explain the rest
			QString Title = Action->text().remove(QRegularExpression("&(?!&)")).remove("...");
			QString Text = Action->statusTip();
			if (!Text.endsWith('.'))
				Text += '.';
			Action->setWhatsThis(QString("<p><b>%1</b></p><p>%2</p>").arg(Title.toHtmlEscaped(), Text.toHtmlEscaped()));
		}
		connect(Action, &QAction::triggered, this, &swMainWindow::ActionTriggered);
		addAction(Action);
		mActions[CommandIdx] = Action;
	}

	mActions[SW_HELP_WHATS_THIS]->setToolTip(mActions[SW_HELP_WHATS_THIS]->statusTip());
	mActions[SW_FILE_NEW]->setToolTip(tr("New Model"));
	mActions[SW_FILE_OPEN]->setToolTip(tr("Open Model"));
	mActions[SW_FILE_SAVE]->setToolTip(tr("Save Model"));

	mActions[SW_FILE_NEW]->setIcon(swCreatePaintedIcon(swPaintedIcon::FileNew));

	mActions[SW_FILE_SAVE]->setIcon(swCreatePaintedIcon(swPaintedIcon::FileSave));

	QIcon FileOpenIcon = swCreatePaintedIcon(swPaintedIcon::Directory);
	mActions[SW_FILE_OPEN]->setIcon(FileOpenIcon);
	mActions[SW_VIEW_TERMINAL_OPEN_MODEL_DIRECTORY]->setIcon(FileOpenIcon);
	mActions[SW_VIEW_TERMINAL_OPEN_MODEL_DIRECTORY]->setToolTip(tr("Open Model Directory"));

	mActions[SW_EDIT_UNDO]->setIcon(swCreatePaintedIcon(swPaintedIcon::EditUndo));

	mActions[SW_EDIT_REDO]->setIcon(swCreatePaintedIcon(swPaintedIcon::EditRedo));

	mActions[SW_EDIT_ACTION_INSERT]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionInsert));

	mActions[SW_EDIT_ACTION_POINT_LIGHT]->setIcon(swCreatePaintedIcon(swPaintedIcon::LightPoint));

	mActions[SW_EDIT_ACTION_SPOTLIGHT]->setIcon(swCreatePaintedIcon(swPaintedIcon::LightSpot));

	mActions[SW_EDIT_ACTION_DIRECTIONAL_LIGHT]->setIcon(swCreatePaintedIcon(swPaintedIcon::LightDirectional));

	mActions[SW_EDIT_ACTION_AREA_LIGHT]->setIcon(swCreatePaintedIcon(swPaintedIcon::LightArea));

	mActions[SW_EDIT_ACTION_SELECT]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionSelect));

	mActions[SW_EDIT_ACTION_MOVE]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionMove));

	mActions[SW_EDIT_ACTION_ROTATE]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionRotate));

	mActions[SW_EDIT_ACTION_ERASE]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionErase));

	mActions[SW_EDIT_ACTION_PAINT]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionPaint));
	mActions[SW_EDIT_ACTION_JOINTS]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionJoints));
	mActions[SW_EDIT_ACTION_VECTOR_CONNECTION]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionVectorConnection));

	mActions[SW_EDIT_ACTION_COLOR_PICKER]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionPickerColor));

	mActions[SW_EDIT_ACTION_ZOOM]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionZoom));

	mActions[SW_EDIT_ACTION_PAN]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionPan));

	mActions[SW_EDIT_ACTION_CAMERA]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionCamera));
	mActions[SW_EDIT_ACTION_ROTATE_VIEW]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionViewRotate));
	mActions[SW_EDIT_ACTION_ROLL]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionRoll));
	mActions[SW_EDIT_ACTION_ZOOM_REGION]->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionZoomRegion));
	mActions[SW_VIEW_TIME_FIRST]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimeFirst));
	mActions[SW_VIEW_TIME_PREVIOUS]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimePrevious));
	mActions[SW_VIEW_TIME_NEXT]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimeNext));
	mActions[SW_VIEW_TIME_LAST]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimeLast));
	mActions[SW_VIEW_TIME_PLAY]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimePlay));
	mActions[SW_VIEW_TIME_STOP]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimeStop));
	mActions[SW_VIEW_TIME_ADD_KEYS]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimeKeysAdd));
	mActions[SW_VIEW_TIME_SET_KEYS]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimeKeysSet));
	mActions[SW_VIEW_TIME_REMOVE_KEYS]->setIcon(swCreatePaintedIcon(swPaintedIcon::TimeKeysRemove));

	mActions[SW_EDIT_SNAP_MOVE_TOGGLE]->setCheckable(true);
	mActions[SW_EDIT_SNAP_ANGLE_TOGGLE]->setCheckable(true);
	mActions[SW_VIEW_CAMERA_NONE]->setCheckable(true);
	mActions[SW_VIEW_TIME_ADD_KEYS]->setCheckable(true);
	mActions[SW_VIEW_STEP_VIEW_TOGGLE_FOLLOW]->setCheckable(true);
	mActions[SW_VIEW_STEP_VIEW_TOGGLE_FOLLOW]->setChecked(swGetPreferences().mFollowStepViews);
	mActions[SW_PART_TOGGLE_FIRST_AT_ORIGIN]->setCheckable(true);
	mActions[SW_PART_CONTROL_POINT_TANGENT]->setCheckable(true);
	mActions[SW_EDIT_TOGGLE_SHADOW_LIBRARY]->setCheckable(true);
	mActions[SW_EDIT_SNAP_CONNECTION_TOGGLE]->setCheckable(true);
	mActions[SW_EDIT_SNAP_CONNECTION_JOINT_TOGGLE]->setCheckable(true);

	QActionGroup* ActionConnectionSideGroup = new QActionGroup(this);

	for (int ActionIndex = SW_EDIT_SNAP_CONNECTION_SIDE_GRAB_AND_POINTER; ActionIndex <= SW_EDIT_SNAP_CONNECTION_SIDE_FRONT_ONLY; ActionIndex++)
	{
		mActions[ActionIndex]->setCheckable(true);
		ActionConnectionSideGroup->addAction(mActions[ActionIndex]);
	}

	mActions[SW_VIEW_LOCK_INTERFACE]->setCheckable(true);
	UpdateShadowLibraryAction();

	for (int ActionIndex = SW_VIEW_TOOLBAR_FIRST; ActionIndex <= SW_VIEW_TOOLBAR_LAST; ActionIndex++)
		mActions[ActionIndex]->setCheckable(true);

	QActionGroup* ActionRelativeGroup = new QActionGroup(this);
	for (int ActionIdx = SW_EDIT_TRANSFORM_RELATIVE; ActionIdx <= SW_EDIT_TRANSFORM_ABSOLUTE; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionRelativeGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionSeparateGroup = new QActionGroup(this);
	for (int ActionIdx = SW_EDIT_TRANSFORM_SEPARATELY; ActionIdx <= SW_EDIT_TRANSFORM_TOGETHER; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionSeparateGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionSnapXYGroup = new QActionGroup(this);
	for (int ActionIdx = SW_EDIT_SNAP_MOVE_XY0; ActionIdx <= SW_EDIT_SNAP_MOVE_XY9; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionSnapXYGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionSnapZGroup = new QActionGroup(this);
	for (int ActionIdx = SW_EDIT_SNAP_MOVE_Z0; ActionIdx <= SW_EDIT_SNAP_MOVE_Z9; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionSnapZGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionSnapAngleGroup = new QActionGroup(this);
	for (int ActionIdx = SW_EDIT_SNAP_ANGLE0; ActionIdx <= SW_EDIT_SNAP_ANGLE_CUSTOM; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionSnapAngleGroup->addAction(mActions[ActionIdx]);
	}

	mActions[SW_EDIT_SNAP_ORBIT_TOGGLE]->setCheckable(true);

	QActionGroup* ActionTransformTypeGroup = new QActionGroup(this);
	for (int ActionIdx = SW_EDIT_TRANSFORM_ABSOLUTE_TRANSLATION; ActionIdx <= SW_EDIT_TRANSFORM_RELATIVE_ROTATION; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionTransformTypeGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionToolGroup = new QActionGroup(this);
	for (int ActionIdx = SW_EDIT_ACTION_FIRST; ActionIdx <= SW_EDIT_ACTION_LAST; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionToolGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionCameraGroup = new QActionGroup(this);
	ActionCameraGroup->addAction(mActions[SW_VIEW_CAMERA_NONE]);
	for (int ActionIdx = SW_VIEW_CAMERA_FIRST; ActionIdx <= SW_VIEW_CAMERA_LAST; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionCameraGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionPerspectiveGroup = new QActionGroup(this);
	for (int ActionIdx = SW_VIEW_PROJECTION_FIRST; ActionIdx <= SW_VIEW_PROJECTION_LAST; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionPerspectiveGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionShadingGroup = new QActionGroup(this);
	for (int ActionIdx = SW_VIEW_SHADING_FIRST; ActionIdx <= SW_VIEW_SHADING_LAST; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionShadingGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ActionLightingGroup = new QActionGroup(this);
	for (int ActionIdx = SW_VIEW_LIGHTING_FIRST; ActionIdx <= SW_VIEW_LIGHTING_LAST; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ActionLightingGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* SelectionModeGroup = new QActionGroup(this);
	for (int ActionIdx = SW_EDIT_SELECTION_MODE_FIRST; ActionIdx <= SW_EDIT_SELECTION_MODE_LAST; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		SelectionModeGroup->addAction(mActions[ActionIdx]);
	}

	QActionGroup* ModelGroup = new QActionGroup(this);
	for (int ActionIdx = SW_MODEL_FIRST; ActionIdx <= SW_MODEL_LAST; ActionIdx++)
	{
		mActions[ActionIdx]->setCheckable(true);
		ModelGroup->addAction(mActions[ActionIdx]);
	}

	UpdateShortcuts();
}

void swMainWindow::CreateMenus()
{
	QMenu* TransformMenu = new QMenu(tr("Transform"), this);
	TransformMenu->addAction(mActions[SW_EDIT_TRANSFORM_RELATIVE_TRANSLATION]);
	TransformMenu->addAction(mActions[SW_EDIT_TRANSFORM_ABSOLUTE_TRANSLATION]);
	TransformMenu->addAction(mActions[SW_EDIT_TRANSFORM_RELATIVE_ROTATION]);
	TransformMenu->addAction(mActions[SW_EDIT_TRANSFORM_ABSOLUTE_ROTATION]);
	mActions[SW_EDIT_TRANSFORM]->setMenu(TransformMenu);

	mCameraMenu = new QMenu(tr("C&ameras"), this);
	mCameraMenu->setObjectName("Camera");
	mCameraMenu->addAction(mActions[SW_VIEW_CAMERA_NONE]);

	for (int actionIdx = SW_VIEW_CAMERA_FIRST; actionIdx <= SW_VIEW_CAMERA_LAST; actionIdx++)
		mCameraMenu->addAction(mActions[actionIdx]);

	connect(mCameraMenu, &QMenu::aboutToShow, this, &swMainWindow::CameraMenuAboutToShow);

	mViewpointMenu = new QMenu(tr("View&points"), this);
	mViewpointMenu->setObjectName("Viewpoint");
	mViewpointMenu->addAction(mActions[SW_VIEW_VIEWPOINT_FRONT]);
	mViewpointMenu->addAction(mActions[SW_VIEW_VIEWPOINT_BACK]);
	mViewpointMenu->addAction(mActions[SW_VIEW_VIEWPOINT_LEFT]);
	mViewpointMenu->addAction(mActions[SW_VIEW_VIEWPOINT_RIGHT]);
	mViewpointMenu->addAction(mActions[SW_VIEW_VIEWPOINT_TOP]);
	mViewpointMenu->addAction(mActions[SW_VIEW_VIEWPOINT_BOTTOM]);
	mViewpointMenu->addAction(mActions[SW_VIEW_VIEWPOINT_HOME]);
	mViewpointMenu->addSeparator();
	mViewpointMenu->addAction(mActions[SW_VIEW_STEP_VIEW_EDIT]);
	mViewpointMenu->addAction(mActions[SW_VIEW_STEP_VIEW_ADD]);
	mViewpointMenu->addAction(mActions[SW_VIEW_STEP_VIEW_TOGGLE_FOLLOW]);
	mCutawayMenu = new QMenu(tr("&Cutaway"), this);
	mCutawayMenu->setObjectName("Cutaway");
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_CUBE]);
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_SPHERE]);
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_CYLINDER]);
	mCutawayMenu->addSeparator();
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_GROW]);
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_SHRINK]);
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_PUSH_IN]);
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_PULL_OUT]);
	mCutawayMenu->addSeparator();
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_SHADE_COLOR]);
	mCutawayMenu->addAction(mActions[SW_VIEW_CUTAWAY_REMOVE]);

	mViewpointMenu->addSeparator();
	mViewpointMenu->addAction(mActions[SW_VIEW_NORMAL_TO_FACE]);

	mProjectionMenu = new QMenu(tr("Projection"), this);
	mProjectionMenu->setObjectName("Projection");
	mProjectionMenu->addAction(mActions[SW_VIEW_PROJECTION_PERSPECTIVE]);
	mProjectionMenu->addAction(mActions[SW_VIEW_PROJECTION_ORTHOGRAPHIC]);

	connect(mProjectionMenu, &QMenu::aboutToShow, this, &swMainWindow::ProjectionMenuAboutToShow);

	mShadingMenu = new QMenu(tr("&Shading"), this);
	mShadingMenu->setObjectName("Shading");

	for (swShadingMode ShadingMode : ShadingModeMenuOrder)
		mShadingMenu->addAction(mActions[SW_VIEW_SHADING_FIRST + static_cast<int>(ShadingMode)]);

	mShadingMenu->addSeparator();

	for (swLightingStyle LightingStyle : LightingStyleMenuOrder)
		mShadingMenu->addAction(mActions[SW_VIEW_LIGHTING_FIRST + static_cast<int>(LightingStyle)]);

	mToolsMenu = new QMenu(tr("Tools"), this);
	mToolsMenu->setObjectName("Tools");
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_INSERT]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_POINT_LIGHT]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_SPOTLIGHT]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_DIRECTIONAL_LIGHT]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_AREA_LIGHT]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_CAMERA]);
	mToolsMenu->addSeparator();
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_SELECT]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_MOVE]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_ROTATE]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_VECTOR_CONNECTION]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_JOINTS]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_ERASE]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_PAINT]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_COLOR_PICKER]);
	mToolsMenu->addSeparator();
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_ZOOM]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_PAN]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_ROTATE_VIEW]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_ROLL]);
	mToolsMenu->addAction(mActions[SW_EDIT_ACTION_ZOOM_REGION]);

	QMenu* FileMenu = menuBar()->addMenu(tr("&File"));
	connect(FileMenu, &QMenu::aboutToShow, this, &swMainWindow::FileMenuAboutToShow);
	FileMenu->addAction(mActions[SW_FILE_NEW]);
	FileMenu->addAction(mActions[SW_FILE_OPEN]);
	FileMenu->addSeparator();
	FileMenu->addAction(mActions[SW_FILE_SAVE]);
	FileMenu->addAction(mActions[SW_FILE_SAVE_AS]);
	FileMenu->addAction(mActions[SW_FILE_PRINT]);
	FileMenu->addSeparator();
	FileMenu->addAction(mActions[SW_FILE_MERGE]);
	QMenu* ImportMenu = FileMenu->addMenu(tr("&Import"));
	ImportMenu->setObjectName("Import");
	ImportMenu->addAction(mActions[SW_FILE_IMPORT_LDD]);
	ImportMenu->addAction(mActions[SW_FILE_IMPORT_INVENTORY]);
	QMenu* ExportMenu = FileMenu->addMenu(tr("&Export"));
	ExportMenu->setObjectName("Export");
	ExportMenu->addAction(mActions[SW_FILE_EXPORT_3DS]);
	ExportMenu->addAction(mActions[SW_FILE_EXPORT_BRICKLINK]);
	ExportMenu->addAction(mActions[SW_FILE_EXPORT_COLLADA]);
	ExportMenu->addAction(mActions[SW_FILE_EXPORT_CSV]);
	ExportMenu->addAction(mActions[SW_FILE_EXPORT_KMZ]);
	ExportMenu->addAction(mActions[SW_FILE_EXPORT_POVRAY]);
	ExportMenu->addAction(mActions[SW_FILE_EXPORT_WAVEFRONT]);
	FileMenu->addSeparator();
	FileMenu->addAction(mActions[SW_FILE_RELOAD]);
	FileMenu->addAction(mActions[SW_FILE_RELOAD_LIBRARY]);
	FileMenu->addAction(mActions[SW_FILE_MISSING_PARTS]);
	FileMenu->addSeparator();
	FileMenu->addAction(mActions[SW_MODEL_PROPERTIES]);
	FileMenu->addSeparator();
	FileMenu->addAction(mActions[SW_FILE_SAVE_IMAGE]);
	FileMenu->addAction(mActions[SW_FILE_INSTRUCTIONS]);
#ifndef SW_DISABLE_RENDER_DIALOG
	QMenu* RenderMenu = FileMenu->addMenu(tr("Ren&der"));
	RenderMenu->setObjectName("Render");
	RenderMenu->addAction(mActions[SW_FILE_RENDER_BLENDER]);
	RenderMenu->addAction(mActions[SW_FILE_RENDER_POVRAY]);
#endif
	FileMenu->addSeparator();
	FileMenu->addAction(mActions[SW_FILE_RECENT1]);
	FileMenu->addAction(mActions[SW_FILE_RECENT2]);
	FileMenu->addAction(mActions[SW_FILE_RECENT3]);
	FileMenu->addAction(mActions[SW_FILE_RECENT4]);
	mActionFileRecentSeparator = FileMenu->addSeparator();
	FileMenu->addAction(mActions[SW_FILE_EXIT]);

	QMenu* EditMenu = menuBar()->addMenu(tr("&Edit"));
	EditMenu->addAction(mActions[SW_EDIT_UNDO]);
	EditMenu->addAction(mActions[SW_EDIT_REDO]);
	EditMenu->addSeparator();
	EditMenu->addAction(mActions[SW_EDIT_CUT]);
	EditMenu->addAction(mActions[SW_EDIT_COPY]);
	EditMenu->addAction(mActions[SW_EDIT_PASTE]);
	EditMenu->addAction(mActions[SW_EDIT_PASTE_STEPS]);
	EditMenu->addSeparator();
	EditMenu->addAction(mActions[SW_EDIT_FIND]);
	EditMenu->addSeparator();
	EditMenu->addAction(mActions[SW_EDIT_SELECT_ALL]);
	EditMenu->addAction(mActions[SW_EDIT_SELECT_NONE]);
	EditMenu->addAction(mActions[SW_EDIT_SELECT_INVERT]);
	EditMenu->addAction(mActions[SW_EDIT_SELECT_ADJACENT]);
	EditMenu->addAction(mActions[SW_EDIT_SELECT_CONNECTED]);
	EditMenu->addAction(mActions[SW_EDIT_SELECT_BY_NAME]);
	EditMenu->addMenu(mSelectionModeMenu);
	EditMenu->addSeparator();
	EditMenu->addMenu(mTransformMenu);
	EditMenu->addMenu(mMovementSnapMenu);
	EditMenu->addMenu(mRotationSnapMenu);
	EditMenu->addMenu(mToolsMenu);
	EditMenu->addSeparator();
	EditMenu->addAction(mActions[SW_VIEW_PREFERENCES]);

	QMenu* ViewMenu = menuBar()->addMenu(tr("&View"));
	QMenu* ToolBarsMenu = ViewMenu->addMenu(tr("T&oolbars"));
	ToolBarsMenu->setObjectName("Toolbars");
	connect(ToolBarsMenu, &QMenu::aboutToShow, this, &swMainWindow::UpdateDockWidgetActions);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_PARTS]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_COLORS]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_PROPERTIES]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_STEPS]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_PREVIEW]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_MINIFIGURE_BUILDER]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_EXPLODE]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_JOINTS]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_POSES]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_KEYFRAMES]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_TERMINAL]);
	ToolBarsMenu->addSeparator();
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_STANDARD]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_TOOLS]);
	ToolBarsMenu->addAction(mActions[SW_VIEW_TOOLBAR_TIME]);
	ToolBarsMenu->addSeparator();
	ToolBarsMenu->addAction(mActions[SW_VIEW_LOCK_INTERFACE]);
	ViewMenu->addSeparator();
	ViewMenu->addAction(mActions[SW_VIEW_ZOOM_EXTENTS]);
	ViewMenu->addAction(mActions[SW_VIEW_LOOK_AT]);
	ViewMenu->addMenu(mViewpointMenu);
	ViewMenu->addMenu(mCutawayMenu);
	ViewMenu->addMenu(mCameraMenu);
	ViewMenu->addMenu(mProjectionMenu);
	ViewMenu->addMenu(mShadingMenu);
	ViewMenu->addSeparator();
	ViewMenu->addAction(mActions[SW_VIEW_SPLIT_HORIZONTAL]);
	ViewMenu->addAction(mActions[SW_VIEW_SPLIT_VERTICAL]);
	ViewMenu->addAction(mActions[SW_VIEW_REMOVE_VIEW]);
	ViewMenu->addAction(mActions[SW_VIEW_RESET_VIEWS]);
	ViewMenu->addSeparator();
	ViewMenu->addAction(mActions[SW_VIEW_FULL_SCREEN]);

	QMenu* PartMenu = menuBar()->addMenu(tr("&Part"));
	PartMenu->addAction(mActions[SW_PART_INSERT]);
	PartMenu->addAction(mActions[SW_PART_DELETE]);
	PartMenu->addAction(mActions[SW_PART_DUPLICATE]);
	PartMenu->addSeparator();
	PartMenu->addAction(mActions[SW_PART_PAINT_SELECTED]);
	PartMenu->addAction(mActions[SW_PART_ARRAY]);
	PartMenu->addAction(mActions[SW_PART_RESET_PIVOT_POINT]);
	PartMenu->addAction(mActions[SW_PART_REMOVE_KEY_FRAMES]);
	PartMenu->addSeparator();
	QMenu* JointMenu = PartMenu->addMenu(tr("&Joint"));
	JointMenu->setObjectName("Joint");
	JointMenu->addAction(mActions[SW_PART_JOINT_MODE]);
	JointMenu->addAction(mActions[SW_PART_JOINT_MODE_END]);
	JointMenu->addSeparator();
	JointMenu->addAction(mActions[SW_PART_SET_JOINT]);

	// joint mode starts after the selection
	connect(JointMenu, &QMenu::aboutToShow, this, [this]()
	{
		const swModel* ActiveModel = GetActiveModel();
		mActions[SW_PART_JOINT_MODE_END]->setEnabled(ActiveModel && ActiveModel->IsJointFocused());
	});
	JointMenu->addAction(mActions[SW_PART_JOINT_MOVE]);
	JointMenu->addAction(mActions[SW_PART_JOINT_ROTATE]);
	QMenu* GroupMenu = PartMenu->addMenu(tr("&Group"));
	GroupMenu->setObjectName("Group");
	GroupMenu->addAction(mActions[SW_PART_GROUP]);
	GroupMenu->addAction(mActions[SW_PART_UNGROUP]);
	GroupMenu->addAction(mActions[SW_PART_GROUP_ADD]);
	GroupMenu->addAction(mActions[SW_PART_GROUP_REMOVE]);
	GroupMenu->addAction(mActions[SW_PART_GROUP_EDIT]);
	QMenu* VisibilityMenu = PartMenu->addMenu(tr("&Visibility"));
	VisibilityMenu->setObjectName("Visibility");
	VisibilityMenu->addAction(mActions[SW_PART_HIDE_SELECTED]);
	VisibilityMenu->addAction(mActions[SW_PART_HIDE_UNSELECTED]);
	VisibilityMenu->addAction(mActions[SW_PART_UNHIDE_SELECTED]);
	VisibilityMenu->addAction(mActions[SW_PART_UNHIDE_ALL]);

	QMenu* StepMenu = menuBar()->addMenu(tr("&Steps"));
	StepMenu->addAction(mActions[SW_VIEW_TIME_FIRST]);
	StepMenu->addAction(mActions[SW_VIEW_TIME_PREVIOUS]);
	StepMenu->addAction(mActions[SW_VIEW_TIME_NEXT]);
	StepMenu->addAction(mActions[SW_VIEW_TIME_LAST]);
	StepMenu->addSeparator();
	StepMenu->addAction(mActions[SW_VIEW_TIME_INSERT_BEFORE]);
	StepMenu->addAction(mActions[SW_VIEW_TIME_INSERT_AFTER]);
	StepMenu->addAction(mActions[SW_VIEW_TIME_DELETE]);
	StepMenu->addSeparator();
	StepMenu->addAction(mActions[SW_VIEW_TIME_ADD_KEYS]);
	StepMenu->addAction(mActions[SW_VIEW_TIME_SET_KEYS]);
	StepMenu->addAction(mActions[SW_VIEW_TIME_REMOVE_KEYS]);
	StepMenu->addSeparator();
	StepMenu->addAction(mActions[SW_VIEW_TIME_PLAY]);
	StepMenu->addAction(mActions[SW_VIEW_TIME_STOP]);

	QMenu* ModelMenu = menuBar()->addMenu(tr("&Models"));
	ModelMenu->addAction(mActions[SW_PART_MINIFIGURE_BUILDER]);
	ModelMenu->addSeparator();
	ModelMenu->addAction(mActions[SW_MODEL_NEW]);
	ModelMenu->addAction(mActions[SW_MODEL_LIST]);
	ModelMenu->addSeparator();
	ModelMenu->addAction(mActions[SW_PART_EDIT_SELECTED_SUBMODEL]);
	ModelMenu->addAction(mActions[SW_PART_EDIT_END_SUBMODEL]);
	ModelMenu->addAction(mActions[SW_PART_VIEW_SELECTED_MODEL]);
	ModelMenu->addAction(mActions[SW_PART_INLINE_SELECTED_MODELS]);
	ModelMenu->addAction(mActions[SW_PART_FLATTEN_MODEL]);
	ModelMenu->addAction(mActions[SW_PART_MOVE_SELECTION_TO_MODEL]);
	ModelMenu->addSeparator();
	for (int ModelIdx = SW_MODEL_FIRST; ModelIdx <= SW_MODEL_LAST; ModelIdx++)
		ModelMenu->addAction(mActions[ModelIdx]);

	QMenu* HelpMenu = menuBar()->addMenu(tr("&Help"));
	HelpMenu->addAction(mActions[SW_HELP_WHATS_THIS]);
	HelpMenu->addSeparator();
	HelpMenu->addAction(mActions[SW_HELP_HOME_PAGE]);
	HelpMenu->addAction(mActions[SW_HELP_BUG_REPORT]);
#ifndef Q_OS_MACOS
	HelpMenu->addSeparator();
#endif
	HelpMenu->addAction(mActions[SW_HELP_ABOUT]);

	// menus show text only
	std::function<void(QMenu*)> HideMenuIcons = [&HideMenuIcons](QMenu* Menu)
	{
		for (QAction* Action : Menu->actions())
		{
			Action->setIconVisibleInMenu(false);

			if (Action->menu())
				HideMenuIcons(Action->menu());
		}
	};

	for (QAction* MenuAction : menuBar()->actions())
		if (MenuAction->menu())
			HideMenuIcons(MenuAction->menu());
}

void swMainWindow::CreateToolBars()
{
	mSelectionModeMenu = new QMenu(tr("Selection Mode"), this);
	mSelectionModeMenu->setObjectName("Selection Mode");
	for (int ModeIdx = SW_EDIT_SELECTION_MODE_FIRST; ModeIdx <= SW_EDIT_SELECTION_MODE_LAST; ModeIdx++)
		mSelectionModeMenu->addAction(mActions[ModeIdx]);

	QAction* SelectionModeAction = new QAction(tr("Selection Mode"), this);
	SelectionModeAction->setStatusTip(tr("Change selection mode"));
	SelectionModeAction->setToolTip(tr("Choose which related parts are included when selecting a part."));
	SelectionModeAction->setWhatsThis(tr("<p><b>Selection Mode</b></p><p>Choose the rule applied when you pick a part in the model view. Single selects that part; the other modes include matching part types, matching colors, or both. For example, color selection lets you pick matching red parts without selecting each one separately.</p>"));
	SelectionModeAction->setIcon(swCreatePaintedIcon(swPaintedIcon::ActionSelect));
	SelectionModeAction->setMenu(mSelectionModeMenu);

	mTransformMenu = new QMenu(tr("Transform"), this);
	mTransformMenu->setObjectName("Transform");
	mTransformMenu->addAction(mActions[SW_EDIT_TRANSFORM_RELATIVE]);
	mTransformMenu->addAction(mActions[SW_EDIT_TRANSFORM_ABSOLUTE]);
	mTransformMenu->addSeparator();
	mTransformMenu->addAction(mActions[SW_EDIT_TRANSFORM_TOGETHER]);
	mTransformMenu->addAction(mActions[SW_EDIT_TRANSFORM_SEPARATELY]);

	QAction* TransformAction = new QAction(tr("Transform"), this);
	TransformAction->setStatusTip(tr("Transform Options"));
	TransformAction->setToolTip(tr("Choose coordinate axes and whether selected parts rotate together."));
	TransformAction->setWhatsThis(tr("<p><b>Transform Options</b></p><p>Choose the axes and pivot used for interactive transforms. Relative Transforms uses the focused object's orientation, so movement along X follows that object's local X axis. Absolute Transforms uses the model axes. Rotate Together rotates the selection around a shared pivot; Rotate Separately rotates each part around its own origin.</p>"));
	TransformAction->setIcon(swCreatePaintedIcon(swPaintedIcon::TransformTranslationRelative));
	TransformAction->setMenu(mTransformMenu);

	QMenu* SnapXYMenu = new QMenu(tr("Snap XY"), this);
	for (int actionIdx = SW_EDIT_SNAP_MOVE_XY0; actionIdx <= SW_EDIT_SNAP_MOVE_XY9; actionIdx++)
		SnapXYMenu->addAction(mActions[actionIdx]);

	QMenu* SnapZMenu = new QMenu(tr("Snap Z"), this);
	for (int actionIdx = SW_EDIT_SNAP_MOVE_Z0; actionIdx <= SW_EDIT_SNAP_MOVE_Z9; actionIdx++)
		SnapZMenu->addAction(mActions[actionIdx]);

	mMovementSnapMenu = new QMenu(tr("Movement Snap"), this);
	mMovementSnapMenu->addAction(mActions[SW_EDIT_SNAP_MOVE_TOGGLE]);
	mMovementSnapMenu->addSeparator();
	mMovementSnapMenu->addMenu(SnapXYMenu);
	mMovementSnapMenu->addMenu(SnapZMenu);
	mMovementSnapMenu->addSeparator();
	mMovementSnapMenu->addAction(mActions[SW_EDIT_SNAP_CONNECTION_TOGGLE]);
	mMovementSnapMenu->addAction(mActions[SW_EDIT_SNAP_CONNECTION_JOINT_TOGGLE]);

	mConnectionSideMenu = mMovementSnapMenu->addMenu(tr("Connection Side"));

	for (int ActionIndex = SW_EDIT_SNAP_CONNECTION_SIDE_GRAB_AND_POINTER; ActionIndex <= SW_EDIT_SNAP_CONNECTION_SIDE_FRONT_ONLY; ActionIndex++)
		mConnectionSideMenu->addAction(mActions[ActionIndex]);

	QAction* MoveAction = new QAction(tr("Movement Snap"), this);
	MoveAction->setStatusTip(tr("Snap translations to fixed intervals"));
	MoveAction->setToolTip(tr("Choose movement snapping intervals for XY and Z."));
	MoveAction->setWhatsThis(tr("<p><b>Movement Snap</b></p><p>Choose how far objects move in each snapped increment. XY controls movement across the base plane; Z controls vertical movement, so they can use different intervals. Turn snapping off for free placement, then enable it again when you need consistent spacing.</p>"));
	MoveAction->setIcon(swCreatePaintedIcon(swPaintedIcon::SnapMove));
	MoveAction->setMenu(mMovementSnapMenu);

	mRotationSnapMenu = new QMenu(tr("Rotation Snap"), this);
	mRotationSnapMenu->addAction(mActions[SW_EDIT_SNAP_ANGLE_TOGGLE]);
	mRotationSnapMenu->addSeparator();
	for (int actionIdx = SW_EDIT_SNAP_ANGLE0; actionIdx <= SW_EDIT_SNAP_ANGLE_CUSTOM; actionIdx++)
		mRotationSnapMenu->addAction(mActions[actionIdx]);
	mRotationSnapMenu->addSeparator();
	mRotationSnapMenu->addAction(mActions[SW_EDIT_SNAP_ORBIT_TOGGLE]);

	QAction* AngleAction = new QAction(tr("Rotation Snap"), this);
	AngleAction->setStatusTip(tr("Snap rotations to fixed intervals"));
	AngleAction->setToolTip(tr("Choose the rotation snapping interval."));
	AngleAction->setWhatsThis(tr("<p><b>Rotation Snap</b></p><p>Choose an angle increment for interactive rotation. For example, a 90-degree increment is useful for quarter turns, while smaller increments allow finer alignment. Turn snapping off for free rotation without fixed angle increments.</p>"));
	AngleAction->setIcon(swCreatePaintedIcon(swPaintedIcon::SnapAngle));
	AngleAction->setMenu(mRotationSnapMenu);

	mStandardToolBar = addToolBar(tr("Standard"));
	mStandardToolBar->setObjectName("StandardToolbar");
	mStandardToolBar->setWhatsThis(tr("<p><b>Standard Toolbar</b></p><p>Use file controls to create, open, and save models, and Undo or Redo to navigate edit history. Before moving or rotating objects, choose the selection rule, coordinate reference, and snapping increments from the four drop-down controls. Help > \"What's This?\" explains individual controls.</p>"));
	mStandardToolBar->addAction(mActions[SW_FILE_NEW]);
	mStandardToolBar->addAction(mActions[SW_FILE_OPEN]);
	mStandardToolBar->addAction(mActions[SW_FILE_SAVE]);
	mStandardToolBar->addSeparator();
	mStandardToolBar->addAction(mActions[SW_EDIT_UNDO]);
	mStandardToolBar->addAction(mActions[SW_EDIT_REDO]);
	mStandardToolBar->addSeparator();
	mStandardToolBar->addAction(SelectionModeAction);
	mStandardToolBar->addAction(TransformAction);
	mStandardToolBar->addAction(MoveAction);
	mStandardToolBar->addAction(AngleAction);

	((QToolButton*)mStandardToolBar->widgetForAction(SelectionModeAction))->setPopupMode(QToolButton::InstantPopup);
	((QToolButton*)mStandardToolBar->widgetForAction(TransformAction))->setPopupMode(QToolButton::InstantPopup);
	((QToolButton*)mStandardToolBar->widgetForAction(MoveAction))->setPopupMode(QToolButton::InstantPopup);
	((QToolButton*)mStandardToolBar->widgetForAction(AngleAction))->setPopupMode(QToolButton::InstantPopup);

	mTimeToolBar = addToolBar(tr("Time"));
	mTimeToolBar->setObjectName("TimeToolbar");
	mTimeToolBar->setWhatsThis(tr("<p><b>Time Toolbar</b></p><p>The arrow buttons move through building steps so you can inspect how the model is assembled. They do not change the step assigned to a part; use the Steps panel for that. Play steps through the model to show the keyed motion and pauses when used again, and Stop goes back to the step playing started from. Set Keys and Remove Keys add or remove the keys of the selected objects at the current step, like the diamonds of the Keyframes panel. Add Keys controls whether edits create animation keys at the current step, allowing properties such as position to vary between steps.</p>"));
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_SET_KEYS]);
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_REMOVE_KEYS]);
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_ADD_KEYS]);
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_FIRST]);
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_PREVIOUS]);
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_PLAY]);
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_STOP]);
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_NEXT]);
	mTimeToolBar->addAction(mActions[SW_VIEW_TIME_LAST]);

	mToolsToolBar = addToolBar(tr("Tools"));
	mToolsToolBar->setObjectName("ToolsToolbar");
	mToolsToolBar->setWhatsThis(tr("<p><b>Tools Toolbar</b></p><p>Choose a tool, then use it in the model view. Insertion tools create parts, lights, or cameras. Editing tools select, transform, remove, or recolor objects. Navigation tools change the viewpoint without changing model geometry. Mouse assignments can be customized in Preferences.</p>"));
	insertToolBarBreak(mToolsToolBar);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_INSERT]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_POINT_LIGHT]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_SPOTLIGHT]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_DIRECTIONAL_LIGHT]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_AREA_LIGHT]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_CAMERA]);
	mToolsToolBar->addSeparator();
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_SELECT]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_MOVE]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_ROTATE]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_VECTOR_CONNECTION]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_JOINTS]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_ERASE]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_PAINT]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_COLOR_PICKER]);
	mToolsToolBar->addSeparator();
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_ZOOM]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_PAN]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_ROTATE_VIEW]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_ROLL]);
	mToolsToolBar->addAction(mActions[SW_EDIT_ACTION_ZOOM_REGION]);
	mToolsToolBar->hide();

	for (QToolBar* ToolBar : { mStandardToolBar, mTimeToolBar, mToolsToolBar })
	{
		swSetupWidgetHelp(ToolBar);

		for (QAction* Action : ToolBar->actions())
		{
			if (Action->isSeparator())
				continue;

			if (QWidget* Button = ToolBar->widgetForAction(Action))
			{
				Button->setWhatsThis(Action->whatsThis());
				Button->setAccessibleName(Action->text().remove('&'));
			}
		}
	}


	mPartsToolBar = new QDockWidget(tr("Parts"), this);
	mPartsToolBar->installEventFilter(this);
	mPartsToolBar->setObjectName("PartsToolbar");
	mPartsToolBar->setWhatsThis(tr("<p><b>Parts</b></p><p>Choose a category or palette and filter its parts. Selecting a part prepares it for insertion; drag it into the model view to place it. Double-click a part to open its preview. Options controls filtering, thumbnails, and list display.</p>"));
	swSetupWidgetHelp(mPartsToolBar);
	mPartSelectionWidget = new swPartSelectionWidget(false, mPartsToolBar);
	mPartsToolBar->setWidget(mPartSelectionWidget);
	addDockWidget(Qt::RightDockWidgetArea, mPartsToolBar);

	connect(mPartsToolBar, &QDockWidget::dockLocationChanged, mPartSelectionWidget, &swPartSelectionWidget::DockLocationChanged);
	connect(mPartSelectionWidget, &swPartSelectionWidget::PartPicked, this, &swMainWindow::PartListPicked);
	connect(mPartSelectionWidget, &swPartSelectionWidget::CurrentPartChanged, this, &swMainWindow::SetInsertPartData);

	mColorsToolBar = new QDockWidget(tr("Colors"), this);
	mColorsToolBar->setObjectName("ColorsToolbar");
	mColorsToolBar->setWhatsThis(tr("<p><b>Colors</b></p><p>Choose the current LDraw color from the swatches. This color is used when inserting or painting parts. To recolor selected parts, use the color button above the swatches. Hover over a swatch for its name and color code.</p><p>Docked at the top or bottom, the swatches line up in one row; scroll the wheel or use the arrows at its ends to move along it, or double-click an arrow to jump to that end.</p>"));
	swSetupWidgetHelp(mColorsToolBar);
	mColorsToolBar->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Maximum);

	mColorList = new swColorList();
	connect(mColorList, &swColorList::ColorChanged, this, &swMainWindow::ColorChanged);

	QWidget* ColorWidget = new QWidget(mColorsToolBar);

	QVBoxLayout* ColorLayout = new QVBoxLayout(ColorWidget);

	QWidget* ColorRow = swCreatePanelRow(ColorWidget);
	ColorLayout->addWidget(ColorRow);

	mColorButton = new QToolButton(ColorWidget);
	mColorButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	mColorButton->setToolTip(tr("Apply the current color to selected parts."));
	mColorButton->setAccessibleName(tr("Change Selection Color"));
	mColorButton->setWhatsThis(tr("<p><b>Change Selection Color</b></p><p>Apply the current color to selected parts. Choosing a swatch sets the current color; this button applies that color to the selection.</p>"));
	swAddPanelRowWidget(ColorRow, mColorButton);
	swSetupPanelButton(mColorButton);

	// button reaches the options button
	mColorButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

	connect(mColorButton, &QToolButton::clicked, this, &swMainWindow::ColorButtonClicked);

	QMenu* ColorOptionsMenu = new QMenu(ColorRow);
	swAddPanelOptionsButton(ColorRow, ColorOptionsMenu, tr("Choose how inserted parts are colored."), tr("Color Options"));
	connect(ColorOptionsMenu, &QMenu::aboutToShow, this, &swMainWindow::ColorOptionsMenuAboutToShow);

	// scroll arrows of the swatch row
	QToolButton* ColorLeftButton = new QToolButton(ColorWidget);
	QToolButton* ColorRightButton = new QToolButton(ColorWidget);

	for (QToolButton* Button : { ColorLeftButton, ColorRightButton })
	{
		const bool Left = Button == ColorLeftButton;

		Button->setIcon(swCreatePaintedIcon(Left ? swPaintedIcon::ArrowLeft : swPaintedIcon::ArrowRight));
		Button->setToolTip(Left ? tr("Scroll the swatches left. Double-click to jump to the first one.") : tr("Scroll the swatches right. Double-click to jump to the last one."));
		Button->setAccessibleName(Left ? tr("Scroll Colors Left") : tr("Scroll Colors Right"));
		Button->setAutoRepeat(true);
		Button->hide();
		swSetupPanelButton(Button);

		connect(Button, &QToolButton::clicked, mColorList, [this, Button, Left]()
		{
			// held buttons repeat while down, a second quick click jumps to the end
			const qint64 Now = QDateTime::currentMSecsSinceEpoch();
			const bool Double = !Button->isDown() && Now - Button->property("swLastClick").toLongLong() < QApplication::doubleClickInterval();

			Button->setProperty("swLastClick", Button->isDown() ? 0 : Now);

			if (Double)
				mColorList->ScrollEnd(Left ? -1 : 1);
			else
				mColorList->ScrollPage(Left ? -1 : 1);
		});
	}

	connect(mColorList, &swColorList::ScrollChanged, this, [ColorLeftButton, ColorRightButton](bool CanScrollLeft, bool CanScrollRight)
	{
		ColorLeftButton->setEnabled(CanScrollLeft);
		ColorRightButton->setEnabled(CanScrollRight);
	});

	ColorLayout->addWidget(ColorLeftButton);
	ColorLayout->addWidget(mColorList);
	ColorLayout->addWidget(ColorRightButton);
	mColorList->setAccessibleName(tr("LDraw Colors"));

	// panels sharing the strip row set its height
	const auto ColorsShareRow = [this]()
	{
		if (!mColorsToolBar->property("swStrip").toBool())
			return false;

		const QRect Rect = mColorsToolBar->geometry();

		for (QDockWidget* Dock : findChildren<QDockWidget*>(QString(), Qt::FindDirectChildrenOnly))
			if (Dock != mColorsToolBar && Dock->isVisible() && !Dock->isFloating() && dockWidgetArea(Dock) == dockWidgetArea(mColorsToolBar) && Dock->geometry().top() < Rect.bottom() && Dock->geometry().bottom() > Rect.top() && !tabifiedDockWidgets(mColorsToolBar).contains(Dock))
				return true;

		return false;
	};

	// as tall as the button and tiles
	const auto FitColors = [this, ColorWidget, ColorLayout, ColorsShareRow]()
	{
		// the strip holds one row or squeezes to its title
		const bool Strip = mColorsToolBar->property("swStrip").toBool();

		ColorLayout->invalidate();

		const int Height = ColorLayout->sizeHint().height();

		ColorWidget->setFixedHeight(Height);
		mColorsToolBar->widget()->setMinimumHeight(Strip ? 1 : 0);
		mColorsToolBar->widget()->setMaximumHeight(Height);

		// after layout, title bar height and rows are current
		QTimer::singleShot(0, this, [this, ColorsShareRow]()
		{
			// never shrink panels sharing its row, unless squeezed to the title bar
			if (ColorsShareRow() || mColorsToolBar->isFloating() || !mColorsToolBar->isVisible() || mColorsToolBar->height() <= mColorsToolBar->minimumSizeHint().height())
				return;

			resizeDocks({ mColorsToolBar }, { mColorsToolBar->sizeHint().height() }, Qt::Vertical);
		});
	};


	connect(mColorList, &swColorList::HeightChanged, this, FitColors);

	// locking changes the title bar height
	connect(mColorsToolBar, &QDockWidget::featuresChanged, this, FitColors);

	// top or bottom docks line the swatches up
	const auto PlaceColors = [this, ColorWidget, ColorLayout, ColorRow, ColorLeftButton, ColorRightButton, FitColors]()
	{
		const Qt::DockWidgetArea Area = dockWidgetArea(mColorsToolBar);
		const bool Strip = !mColorsToolBar->isFloating() && (Area == Qt::TopDockWidgetArea || Area == Qt::BottomDockWidgetArea);

		ColorLayout->setDirection(Strip ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);

		// color button and options end the strip
		ColorLayout->removeWidget(ColorRow);
		ColorLayout->insertWidget(Strip ? ColorLayout->count() : 0, ColorRow);

		for (int Index = 0; Index < ColorLayout->count(); Index++)
			ColorLayout->itemAt(Index)->setAlignment(Strip ? Qt::AlignTop : Qt::Alignment());

		// the strip may span the window
		mColorsToolBar->setProperty("swStrip", Strip);

		if (Strip)
			mColorsToolBar->setMaximumWidth(QWIDGETSIZE_MAX);

		mColorsToolBar->setSizePolicy(Strip ? QSizePolicy::Expanding : QSizePolicy::Maximum, Strip ? QSizePolicy::Expanding : QSizePolicy::Maximum);
		mColorList->setSizePolicy(Strip ? QSizePolicy::Expanding : QSizePolicy::Preferred, QSizePolicy::Fixed);
		mColorButton->setSizePolicy(Strip ? QSizePolicy::Fixed : QSizePolicy::Expanding, QSizePolicy::Fixed);
		ColorLeftButton->setVisible(Strip);
		ColorRightButton->setVisible(Strip);
		mColorList->SetStrip(Strip);

		FitColors();
	};

	connect(mColorsToolBar, &QDockWidget::topLevelChanged, mColorList, [this](bool Floating)
	{
		// undocked panels start small
		if (Floating)
			mColorList->CollapseGroups();
	});
	// neighbours keep their height, the view takes the rest
	const std::shared_ptr<QHash<QDockWidget*, int>> NeighbourHeights = std::make_shared<QHash<QDockWidget*, int>>();

	connect(mColorsToolBar, &QDockWidget::topLevelChanged, this, [this, NeighbourHeights](bool Floating)
	{
		if (Floating)
		{
			NeighbourHeights->clear();

			for (QDockWidget* Dock : findChildren<QDockWidget*>(QString(), Qt::FindDirectChildrenOnly))
				if (Dock != mColorsToolBar && Dock->isVisible() && !Dock->isFloating())
					NeighbourHeights->insert(Dock, Dock->height());
		}

		QTimer::singleShot(0, this, [this, NeighbourHeights]()
		{
			QList<QDockWidget*> Docks;
			QList<int> Heights;

			for (auto Iterator = NeighbourHeights->cbegin(); Iterator != NeighbourHeights->cend(); ++Iterator)
			{
				if (!Iterator.key()->isVisible() || Iterator.key()->isFloating())
					continue;

				Docks.append(Iterator.key());
				Heights.append(Iterator.value());
			}

			if (!mColorsToolBar->isFloating() && mColorsToolBar->isVisible())
			{
				Docks.append(mColorsToolBar);
				Heights.append(mColorsToolBar->sizeHint().height());
			}

			if (!Docks.isEmpty())
				resizeDocks(Docks, Heights, Qt::Vertical);
		});
	});
	connect(mColorsToolBar, &QDockWidget::dockLocationChanged, this, PlaceColors);
	connect(mColorsToolBar, &QDockWidget::topLevelChanged, this, PlaceColors);

	mColorsToolBar->setWidget(swScrollWhenCramped(ColorWidget, mColorsToolBar));
	addDockWidget(Qt::RightDockWidgetArea, mColorsToolBar);

	mPropertiesToolBar = new QDockWidget(tr("Properties"), this);
	mPropertiesToolBar->setObjectName("PropertiesToolbar");
	mPropertiesToolBar->setWhatsThis(tr("<p><b>Properties</b></p><p>Edit properties of the focused object or selection. Available fields depend on whether you select parts, a camera, or a light. Expand a section to see its fields. Keyframe controls mark properties at the current building step.</p><p>The transform fields at the bottom apply an X/Y/Z translation or rotation using the chosen transform mode. Press Enter to apply the values.</p>"));
	swSetupWidgetHelp(mPropertiesToolBar);

	QWidget* PropertiesWidget = new QWidget(mPropertiesToolBar);
	QVBoxLayout* PropertiesLayout = new QVBoxLayout(PropertiesWidget);

	// identity, values, then transform
	QScrollArea* PropertiesScrollArea = new QScrollArea(PropertiesWidget);
	PropertiesScrollArea->setFrameShape(QFrame::NoFrame);
	PropertiesScrollArea->setWidgetResizable(true);
	PropertiesScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	PropertiesLayout->addWidget(PropertiesScrollArea);

	mPropertiesWidget = new swPropertiesWidget(PropertiesScrollArea);
	PropertiesScrollArea->setWidget(mPropertiesWidget);
	PropertiesLayout->insertWidget(0, mPropertiesWidget->GetIdentityRowsWidget());

	QWidget* TransformWidget = swCreatePanelRow(PropertiesWidget);

	// t names the transform row
	QToolButton* TransformNameButton = new QToolButton(TransformWidget);
	TransformNameButton->setText(tr("T"));
	TransformNameButton->setToolTip(tr("Transform"));
	TransformNameButton->setAccessibleName(tr("Transform"));
	TransformNameButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
	swAddPanelRowWidget(TransformWidget, TransformNameButton);
	swSetupPanelButton(TransformNameButton);
	TransformNameButton->setFixedSize(swGetPanelButtonSize());

	// same spin boxes as the transform rows
	mTransformXEdit = new swDoubleSpinBox(TransformWidget);
	mTransformXEdit->setRange(-FLT_MAX, FLT_MAX);
	mTransformXEdit->setAccessibleName(tr("Transform X"));
	mTransformXEdit->setToolTip(tr("Enter the X translation in LDraw units or rotation in degrees."));
	swSetupPanelSpinBox(mTransformXEdit);
	swAddPanelRowWidget(TransformWidget, mTransformXEdit);
	mTransformYEdit = new swDoubleSpinBox(TransformWidget);
	mTransformYEdit->setRange(-FLT_MAX, FLT_MAX);
	mTransformYEdit->setAccessibleName(tr("Transform Y"));
	mTransformYEdit->setToolTip(tr("Enter the Y translation in LDraw units or rotation in degrees."));
	swSetupPanelSpinBox(mTransformYEdit);
	swAddPanelRowWidget(TransformWidget, mTransformYEdit);
	mTransformZEdit = new swDoubleSpinBox(TransformWidget);
	mTransformZEdit->setRange(-FLT_MAX, FLT_MAX);
	mTransformZEdit->setAccessibleName(tr("Transform Z"));
	mTransformZEdit->setToolTip(tr("Enter the Z translation in LDraw units or rotation in degrees."));
	swSetupPanelSpinBox(mTransformZEdit);
	swAddPanelRowWidget(TransformWidget, mTransformZEdit);

	// transform mode button under keyframes
	QToolButton* TransformButton = new QToolButton(TransformWidget);
	TransformButton->setDefaultAction(mActions[SW_EDIT_TRANSFORM]);
	TransformButton->setPopupMode(QToolButton::InstantPopup);
	TransformButton->setToolTip(tr("Choose absolute or relative translation or rotation."));
	TransformButton->setWhatsThis(tr("<p><b>Apply Transform</b></p><p>Choose the translation or rotation mode, enter X/Y/Z values, and press Enter to apply them. Translation values use LDraw units; rotation values use degrees.</p>"));
	swAddPanelRowWidget(TransformWidget, TransformButton);
	swSetupPanelButton(TransformButton);
	TransformButton->setFixedSize(swGetPanelButtonSize());

	PropertiesLayout->addWidget(mPropertiesWidget->GetTransformRowsWidget());
	PropertiesLayout->addWidget(TransformWidget);

	// as tall as the shown rows
	std::shared_ptr<int> LastPanelHeight = std::make_shared<int>(-1);

	auto UpdatePropertiesHeight = [this, PropertiesWidget, PropertiesLayout, PropertiesScrollArea, TransformWidget, LastPanelHeight]()
	{
		// hide empty scrolling rows
		const bool ShowList = mPropertiesWidget->HasVisibleRows();
		const int ListHeight = ShowList ? mPropertiesWidget->sizeHint().height() : 0;
		const int MinimumListHeight = ShowList ? qMin(ListHeight, qMax(mPropertiesWidget->GetMinimumRowsHeight(), swGetPanelButtonSize().height())) : 0;

		// add margins and row spacing
		const QMargins Margins = PropertiesLayout->contentsMargins();
		const int Spacing = swGetLayoutSpacing(PropertiesWidget, Qt::Vertical);
		int PanelHeight = Margins.top() + Margins.bottom() + TransformWidget->sizeHint().height();

		for (const QWidget* Rows : { mPropertiesWidget->GetIdentityRowsWidget(), mPropertiesWidget->GetTransformRowsWidget() })
			if (!Rows->isHidden())
				PanelHeight += Rows->sizeHint().height() + Spacing;

		if (ShowList)
			PanelHeight += ListHeight + Spacing;

		PropertiesScrollArea->setVisible(ShowList);
		PropertiesScrollArea->setMinimumHeight(MinimumListHeight);
		PropertiesScrollArea->setMaximumHeight(ListHeight);
		PropertiesWidget->setMaximumHeight(PanelHeight);

		// only new rows ask for the full height
		if (PanelHeight == *LastPanelHeight)
			return;

		*LastPanelHeight = PanelHeight;

		// ask for the full height unless squeezed to the title bar
		if (!mPropertiesToolBar->isFloating() && mPropertiesToolBar->isVisible() && mPropertiesToolBar->height() > mPropertiesToolBar->minimumSizeHint().height())
			resizeDocks({ mPropertiesToolBar }, { PanelHeight + mPropertiesToolBar->height() - PropertiesWidget->height() }, Qt::Vertical);
	};

	connect(mPropertiesWidget, &swPropertiesWidget::LayoutChanged, this, [UpdatePropertiesHeight]()
	{
		QTimer::singleShot(0, UpdatePropertiesHeight);
	});

	connect(mTransformXEdit, &swDoubleSpinBox::ReturnKeyPressed, mActions[SW_EDIT_TRANSFORM], &QAction::trigger);
	connect(mTransformYEdit, &swDoubleSpinBox::ReturnKeyPressed, mActions[SW_EDIT_TRANSFORM], &QAction::trigger);
	connect(mTransformZEdit, &swDoubleSpinBox::ReturnKeyPressed, mActions[SW_EDIT_TRANSFORM], &QAction::trigger);

	mPropertiesToolBar->setWidget(PropertiesWidget);
	addDockWidget(Qt::RightDockWidgetArea, mPropertiesToolBar);

	mStepsToolBar = new QDockWidget(tr("Steps"), this);
	mStepsToolBar->setObjectName("StepsToolbar");
	mStepsToolBar->setWhatsThis(tr("<p><b>Steps</b></p><p>Select a step to make it current, or select part rows to select those parts in the model. Drag parts between steps or reorder them within a step. Keys rows name the objects with animation keys at a step, and a double-click selects that object there and shows the Keyframes panel. Right-click for step insertion, removal, movement, and visibility commands. Turn the model with the view cube and press Add Step View to save that view in the current step.</p>"));
	swSetupWidgetHelp(mStepsToolBar);
	mStepsToolBar->setAcceptDrops(true);

	mStepsWidget = new swStepsWidget(mStepsToolBar);

	// part steps below the step list
	QWidget* StepsPanel = new QWidget(mStepsToolBar);
	QVBoxLayout* StepsLayout = new QVBoxLayout(StepsPanel);
	StepsLayout->addWidget(mStepsWidget);

	// save the turned view

	QHBoxLayout* StepViewLayout = new QHBoxLayout();

	mStepViewModeCombo = new QComboBox(StepsPanel);
	mStepViewModeCombo->addItems({ tr("Absolute"), tr("Relative"), tr("Default") });
	mStepViewModeCombo->setToolTip(tr("How Add Step View saves the view: absolute angles from the world zero (the front view), relative angles from the home view, or default to go back to the home view for this and the next steps."));
	StepViewLayout->addWidget(mStepViewModeCombo);

	QPushButton* StepViewButton = new QPushButton(tr("Add Step View"), StepsPanel);
	StepViewButton->setToolTip(mActions[SW_VIEW_STEP_VIEW_ADD]->statusTip());
	connect(StepViewButton, &QPushButton::clicked, mActions[SW_VIEW_STEP_VIEW_ADD], &QAction::trigger);
	StepViewLayout->addWidget(StepViewButton, 1);

	StepsLayout->addLayout(StepViewLayout);
	StepsLayout->addWidget(mPropertiesWidget->GetStepRowsWidget());

	mStepsToolBar->setWidget(StepsPanel);
	addDockWidget(Qt::RightDockWidgetArea, mStepsToolBar);

	CreatePreviewWidget();
	CreateTerminalWidget();

	// fill the builder when first shown
	mMinifigureBuilderToolBar = new QDockWidget(tr("Minifigure Builder"), this);
	mMinifigureBuilderToolBar->setObjectName("MinifigureToolbar");
	swSetupWidgetHelp(mMinifigureBuilderToolBar);
	addDockWidget(Qt::RightDockWidgetArea, mMinifigureBuilderToolBar);
	mMinifigureBuilderToolBar->hide();

	connect(mMinifigureBuilderToolBar, &QDockWidget::visibilityChanged, this, [this](bool Visible)
	{
		if (Visible && !mMinifigureBuilderToolBar->widget())
		{
			// as tall as the editor
			swMinifigureBuilderWidget* MinifigureBuilderWidget = new swMinifigureBuilderWidget(mMinifigureBuilderToolBar);
			swFitHeightToContents(MinifigureBuilderWidget);
			mMinifigureBuilderToolBar->setWidget(swScrollWhenCramped(MinifigureBuilderWidget, mMinifigureBuilderToolBar));
			mMinifigureBuilderToolBar->setWhatsThis(MinifigureBuilderWidget->whatsThis());
		}
	});

	mExplodeToolBar = new QDockWidget(tr("Explode"), this);
	mExplodeToolBar->setObjectName("ExplodeToolbar");
	swSetupWidgetHelp(mExplodeToolBar);
	mExplodeWidget = new swExplodeWidget(mExplodeToolBar);
	swFitHeightToContents(mExplodeWidget);
	mExplodeToolBar->setWidget(swScrollWhenCramped(mExplodeWidget, mExplodeToolBar));
	mExplodeToolBar->setWhatsThis(mExplodeWidget->whatsThis());
	addDockWidget(Qt::RightDockWidgetArea, mExplodeToolBar);
	mExplodeToolBar->hide();

	tabifyDockWidget(mPartsToolBar, mPropertiesToolBar);
	tabifyDockWidget(mPropertiesToolBar, mStepsToolBar);
	tabifyDockWidget(mStepsToolBar, mPreviewToolBar);
	mJointsToolBar = new QDockWidget(tr("Joints"), this);
	mJointsToolBar->setObjectName("JointsToolbar");
	swSetupWidgetHelp(mJointsToolBar);
	mJointsWidget = new swJointsWidget(mJointsToolBar);
	mJointsToolBar->setWidget(mJointsWidget);
	mJointsToolBar->setWhatsThis(mJointsWidget->whatsThis());
	addDockWidget(Qt::RightDockWidgetArea, mJointsToolBar);
	mJointsToolBar->hide();

	mPosesToolBar = new QDockWidget(tr("Poses"), this);
	mPosesToolBar->setObjectName("PosesToolbar");
	swSetupWidgetHelp(mPosesToolBar);
	mPosesToolBar->setWidget(new swPosesWidget(mJointsWidget, mPosesToolBar));
	mPosesToolBar->setWhatsThis(mPosesToolBar->widget()->whatsThis());
	addDockWidget(Qt::RightDockWidgetArea, mPosesToolBar);
	mPosesToolBar->hide();

	mKeyframesWidget = new swKeyframesWidget(nullptr);
	mKeyframesToolBar = new QDockWidget(tr("Keyframes"), this);
	mKeyframesToolBar->setObjectName("KeyframesToolbar");
	swSetupWidgetHelp(mKeyframesToolBar);
	mKeyframesToolBar->setAllowedAreas(Qt::TopDockWidgetArea | Qt::BottomDockWidgetArea);
	mKeyframesToolBar->setWidget(mKeyframesWidget);
	mKeyframesToolBar->setWhatsThis(mKeyframesWidget->whatsThis());
	addDockWidget(Qt::BottomDockWidgetArea, mKeyframesToolBar, Qt::Vertical);
	mKeyframesToolBar->hide();
	connect(mKeyframesToolBar, &QDockWidget::visibilityChanged, mKeyframesWidget, [this](bool Visible) { if (Visible) mKeyframesWidget->Update(); });

	tabifyDockWidget(mPreviewToolBar, mMinifigureBuilderToolBar);
	tabifyDockWidget(mMinifigureBuilderToolBar, mExplodeToolBar);
	tabifyDockWidget(mExplodeToolBar, mJointsToolBar);
	tabifyDockWidget(mJointsToolBar, mPosesToolBar);

	connect(mJointsToolBar, &QDockWidget::visibilityChanged, this, []() { swView::UpdateAllViews(); });

	mPartsToolBar->raise();
}

// use to refresh the builder parts from the library
void swMainWindow::UpdateMinifigureBuilder()
{
	swMinifigureBuilderWidget* MinifigureBuilderWidget = mMinifigureBuilderToolBar->findChild<swMinifigureBuilderWidget*>();

	if (MinifigureBuilderWidget)
		MinifigureBuilderWidget->ReloadParts();
}

void swMainWindow::CreateStatusBar()
{
	QStatusBar* StatusBar = new QStatusBar(this);
	setStatusBar(StatusBar);

	// keep the first and last items one spacing in
	StatusBar->setContentsMargins(swGetLayoutSpacing(StatusBar, Qt::Horizontal), 0, swGetLayoutSpacing(StatusBar, Qt::Horizontal), 0);

	mStatusBarLabel = new swElidedLabel();
	StatusBar->addWidget(mStatusBarLabel, 1);
	connect(StatusBar, &QStatusBar::messageChanged, this, &swMainWindow::UpdateStatusSegments);

	mStatusLoadSpinner = new swSpinnerWidget();
	StatusBar->addPermanentWidget(mStatusLoadSpinner);
	mStatusLoadSpinner->hide();

	mStatusLoadFailureLabel = new QLabel();
	constexpr int WarningIconSize = 14;
	const QSize WarningPixelSize = QSize(WarningIconSize, WarningIconSize) * devicePixelRatioF();
	QPixmap WarningPixmap = swCreatePaintedIcon(swPaintedIcon::StatusWarning).pixmap(WarningPixelSize);
	WarningPixmap = WarningPixmap.scaled(WarningPixelSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	WarningPixmap.setDevicePixelRatio(devicePixelRatioF());
	mStatusLoadFailureLabel->setPixmap(WarningPixmap);
	mStatusLoadFailureLabel->setAccessibleName(tr("Asset loading failed"));
	StatusBar->addPermanentWidget(mStatusLoadFailureLabel);
	mStatusLoadFailureLabel->hide();

	mStatusViewLabel = new QLabel();
	StatusBar->addPermanentWidget(mStatusViewLabel);

	mStatusPositionLabel = new QLabel();
	StatusBar->addPermanentWidget(mStatusPositionLabel);

	mStatusSnapLabel = new QLabel();
	StatusBar->addPermanentWidget(mStatusSnapLabel);

	mStatusTimeLabel = new QLabel();
	StatusBar->addPermanentWidget(mStatusTimeLabel);

	// right click toggles segments
	mStatusSegments = swGetProfileInteger(SW_PROFILE_STATUS_BAR_SEGMENTS);
	StatusBar->setContextMenuPolicy(Qt::CustomContextMenu);

	connect(StatusBar, &QWidget::customContextMenuRequested, this, [this, StatusBar](const QPoint& Position)
	{
		const std::pair<int, QString> Segments[] =
		{
			{ SW_STATUS_SEGMENT_SELECTION, tr("Selection") },
			{ SW_STATUS_SEGMENT_VIEW, tr("View Orientation") },
			{ SW_STATUS_SEGMENT_POSITION, tr("Position") },
			{ SW_STATUS_SEGMENT_SNAP, tr("Snap and Transform") },
			{ SW_STATUS_SEGMENT_STEP, tr("Step") }
		};

		QMenu Menu(StatusBar);

		for (const std::pair<int, QString>& Segment : Segments)
		{
			QAction* Action = Menu.addAction(Segment.second);
			Action->setCheckable(true);
			Action->setChecked(mStatusSegments & Segment.first);

			connect(Action, &QAction::toggled, this, [this, Segment](bool Checked)
			{
				mStatusSegments = Checked ? mStatusSegments | Segment.first : mStatusSegments & ~Segment.first;
				swSetProfileInteger(SW_PROFILE_STATUS_BAR_SEGMENTS, mStatusSegments);
				UpdateStatusSegments();
			});
		}

		Menu.exec(StatusBar->mapToGlobal(Position));
	});

	swPartsLibrary* Library = swGetPartsLibrary();
	connect(Library, &swPartsLibrary::AssetStatusChanged, this, &swMainWindow::ScheduleAssetUpdate);
	connect(Library, &swPartsLibrary::PartLoaded, this, [this](swPartData* PartData)
	{
		if (mStatusRequiredAssets.find(PartData) != mStatusRequiredAssets.end())
			ScheduleAssetUpdate();

		// refit views once per load burst
		if (mFitUpdatePending)
			return;

		mFitUpdatePending = true;

		QTimer::singleShot(100, this, [this]()
		{
			mFitUpdatePending = false;
			swView::UpdateFittedViews();
		});
	});
	connect(Library, &swPartsLibrary::PartLoadFailed, this, [this](swPartData* PartData, const QString&)
	{
		if (mStatusRequiredAssets.find(PartData) != mStatusRequiredAssets.end())
			ScheduleAssetUpdate();
	});
}
