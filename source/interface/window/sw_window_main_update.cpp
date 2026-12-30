#include "sw_global.h"
#include "sw_window_main.h"
#include "sw_dialog_instructions.h"
#include "sw_widget_keyframes.h"
#include "sw_widget_explode.h"
#include "sw_widget_joints.h"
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
#include "sw_dialog_missing_parts.h"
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
#include "sw_bricklink.h"

#if SW_ENABLE_GAMEPAD
#include <QtGamepad/QGamepad>
#endif

void swMainWindow::UpdateSelectedObjects(bool SelectionChanged)
{
	int Flags = 0;
	std::vector<swObject*> Selection;
	swObject* Focus = nullptr;

	swModel* ActiveModel = GetActiveModel();
	if (ActiveModel)
		ActiveModel->GetSelectionInformation(&Flags, Selection, &Focus);

	if (SelectionChanged)
	{
		mStepsWidget->UpdateSelection();

		if (ActiveModel)
			ActiveModel->UpdateJointRotate();

		// picked color overrides the part color
		if (swGetPreferences().mInsertColorMode == swInsertColorMode::SelectedPartColor)
		{
			swObject* SelectedPart = (Focus && Focus->IsPart()) ? Focus : nullptr;

			for (size_t ObjectIndex = 0; !SelectedPart && ObjectIndex < Selection.size(); ObjectIndex++)
				if (Selection[ObjectIndex]->IsPart())
					SelectedPart = Selection[ObjectIndex];

			if (SelectedPart && static_cast<swPart*>(SelectedPart)->GetColorIndex() != mColorIndex)
				SetColorIndex(static_cast<swPart*>(SelectedPart)->GetColorIndex());
		}

		mActions[SW_EDIT_CUT]->setEnabled(Flags & SW_SELECTION_SELECTED);
		mActions[SW_EDIT_COPY]->setEnabled(Flags & SW_SELECTION_SELECTED);
		mActions[SW_EDIT_FIND]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		mActions[SW_EDIT_FIND_NEXT]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		mActions[SW_EDIT_FIND_PREVIOUS]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		mActions[SW_EDIT_FIND_ALL]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		mActions[SW_EDIT_REPLACE]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		mActions[SW_EDIT_REPLACE_NEXT]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		mActions[SW_EDIT_REPLACE_ALL]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		mActions[SW_EDIT_SELECT_INVERT]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		UpdateConnectedPartActions(Flags);
		mActions[SW_EDIT_SELECT_BY_NAME]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);
		mActions[SW_EDIT_SELECT_NONE]->setEnabled(Flags & SW_SELECTION_SELECTED);
		mActions[SW_EDIT_SELECT_ALL]->setEnabled(Flags & SW_SELECTION_UNSELECTED);

		mActions[SW_PART_DELETE]->setEnabled(Flags & SW_SELECTION_SELECTED);
		mActions[SW_PART_DUPLICATE]->setEnabled(Flags & SW_SELECTION_SELECTED);
		mActions[SW_PART_PAINT_SELECTED]->setEnabled(Flags & SW_SELECTION_PART);
		mActions[SW_PART_SET_JOINT]->setEnabled((Flags & SW_SELECTION_PART) && !(ActiveModel && ActiveModel->IsJointLocked()));
		mActions[SW_PART_RESET_PIVOT_POINT]->setEnabled(Flags & SW_SELECTION_SELECTED);
		mActions[SW_PART_REMOVE_KEY_FRAMES]->setEnabled(Flags & SW_SELECTION_SELECTED);
		mActions[SW_PART_ARRAY]->setEnabled(Flags & SW_SELECTION_PART);

		if (mExplodeWidget)
			mExplodeWidget->UpdateAnchors();

		mActions[SW_PART_CONTROL_POINT_INSERT]->setEnabled(Flags & SW_SELECTION_CAN_ADD_CONTROL_POINT);
		mActions[SW_PART_CONTROL_POINT_REMOVE]->setEnabled(Flags & SW_SELECTION_CAN_REMOVE_CONTROL_POINT);
		mActions[SW_PART_CONTROL_POINT_TANGENT]->setEnabled(Flags & SW_SELECTION_CAN_CLAMP_TANGENT);
		mActions[SW_PART_CONTROL_POINT_TANGENT]->setChecked(Flags & SW_SELECTION_TANGENT_CLAMPED);
		mActions[SW_PART_CONTROL_POINT_ALIGN_TANGENT]->setEnabled((Flags & SW_SELECTION_CAN_CLAMP_TANGENT) && !(Flags & SW_SELECTION_TANGENT_CLAMPED));
		mActions[SW_PART_CONTROL_POINT_ALIGN_X]->setEnabled(Flags & SW_SELECTION_CONTROL_POINT_FOCUSED);
		mActions[SW_PART_CONTROL_POINT_ALIGN_Y]->setEnabled(Flags & SW_SELECTION_CONTROL_POINT_FOCUSED);
		mActions[SW_PART_CONTROL_POINT_ALIGN_Z]->setEnabled(Flags & SW_SELECTION_CONTROL_POINT_FOCUSED);
		mActions[SW_PART_TRAIN_TRACK_FOCUS_NEXT]->setEnabled(Flags & SW_SELECTION_TRAIN_TRACK_VISIBLE);
		mActions[SW_PART_TRAIN_TRACK_FOCUS_PREVIOUS]->setEnabled(Flags & SW_SELECTION_TRAIN_TRACK_VISIBLE);
		mActions[SW_PART_TRAIN_TRACK_ROTATE]->setEnabled(Flags & SW_SELECTION_TRAIN_TRACK_VISIBLE);
		mActions[SW_PART_HIDE_SELECTED]->setEnabled(Flags & SW_SELECTION_VISIBLE_SELECTED);
		mActions[SW_PART_HIDE_UNSELECTED]->setEnabled(Flags & SW_SELECTION_UNSELECTED);
		mActions[SW_PART_UNHIDE_SELECTED]->setEnabled(Flags & SW_SELECTION_HIDDEN_SELECTED);
		mActions[SW_PART_UNHIDE_ALL]->setEnabled(Flags & SW_SELECTION_HIDDEN);
		mActions[SW_PART_VIEW_SELECTED_MODEL]->setEnabled(Flags & SW_SELECTION_MODEL_SELECTED);
		mActions[SW_PART_MOVE_SELECTION_TO_MODEL]->setEnabled(Flags & SW_SELECTION_PART);
		mActions[SW_PART_INLINE_SELECTED_MODELS]->setEnabled(Flags & SW_SELECTION_MODEL_SELECTED);
		mActions[SW_PART_EDIT_SELECTED_SUBMODEL]->setEnabled(Flags & SW_SELECTION_MODEL_SELECTED);
		mActions[SW_PART_GROUP]->setEnabled(Flags & SW_SELECTION_CAN_GROUP);
		mActions[SW_PART_UNGROUP]->setEnabled(Flags & SW_SELECTION_GROUPED);
		mActions[SW_PART_GROUP_ADD]->setEnabled((Flags & (SW_SELECTION_GROUPED | SW_SELECTION_FOCUS_GROUPED)) == SW_SELECTION_GROUPED);
		mActions[SW_PART_GROUP_REMOVE]->setEnabled(Flags & SW_SELECTION_FOCUS_GROUPED);
		mActions[SW_PART_GROUP_EDIT]->setEnabled((Flags & SW_SELECTION_NO_PARTS) == 0);

		// fixme disable on step 1
		mActions[SW_PART_SHOW_EARLIER]->setEnabled(Flags & SW_SELECTION_PART);
		mActions[SW_PART_SHOW_LATER]->setEnabled(Flags & SW_SELECTION_PART);
		mActions[SW_STEPS_MOVE_SELECTION]->setEnabled(Flags & SW_SELECTION_PART);
		mActions[SW_STEPS_MOVE_SELECTION_BEFORE]->setEnabled(Flags & SW_SELECTION_PART);
		mActions[SW_STEPS_MOVE_SELECTION_AFTER]->setEnabled(Flags & SW_SELECTION_PART);
	}

	mPropertiesWidget->Update(Selection, Focus);

	if (mJointsWidget)
		mJointsWidget->UpdateJoint();

	if (mKeyframesToolBar && mKeyframesToolBar->isVisible())
		mKeyframesWidget->Update();

	swPart* JointPart = ActiveModel ? ActiveModel->GetJointPart() : nullptr;
	const bool HasJoint = JointPart && JointPart->HasJoints();
	const bool JointLocked = HasJoint && ActiveModel->IsJointLocked();
	mActions[SW_PART_JOINT_MOVE]->setEnabled(HasJoint && !JointLocked);
	mActions[SW_PART_JOINT_ROTATE]->setEnabled(HasJoint && !JointLocked);

	if (Focus && Focus->IsPart())
	{
		swPart* Part = (swPart*)Focus;
		int ColorIndex = Part->GetColorIndex();
		quint32 ColorCode = swGetColorCode(ColorIndex);

		PreviewPart(Part->mPartData.Get(), ColorCode, false);
	}
	else if (mPreviewFromSelection && mPreviewWidget && !mPreviewWidget->IsLocked() && !swGetPreferences().mPreviewKeepSelection)
	{
		mPreviewWidget->ClearPreview();
		mPreviewFromSelection = false;
	}

	QString Message;

	if ((Selection.size() == 1) && Focus)
	{
		if (Focus->IsPart())
			Message = tr("%1 - ID: %2 - Weight: %3").arg(Focus->GetName(), ((swPart*)Focus)->mPartData->IsModel() ? tr("N/A") : ((swPart*)Focus)->GetID(), swGetBrickLinkWeightText(((swPart*)Focus)->mPartData.Get()));
		else
			Message = Focus->GetName();
	}
	else if (Selection.size() > 0)
	{
		Message = tr("%n objects selected", nullptr, static_cast<int>(Selection.size()));

		if (Focus && Focus->IsPart())
		{
			// selection total, n/a when a part is unlisted
			std::optional<double> Weight = 0.0;
			int PartCount = 0;

			for (const swObject* Object : Selection)
			{
				if (!Object->IsPart())
					continue;

				PartCount++;
				const std::optional<double> PartWeight = swGetBrickLinkWeight(((const swPart*)Object)->mPartData.Get());
				Weight = Weight && PartWeight ? std::optional<double>(*Weight + *PartWeight) : std::nullopt;
			}

			// total only for two parts or more
			QString WeightText = tr("N/A");

			if (Weight && PartCount > 1)
				WeightText = tr("%1 g Total").arg(QLocale::system().toString(*Weight));
			else if (Weight)
				WeightText = tr("%1 g").arg(QLocale::system().toString(*Weight));

			Message.append(tr(" - %1 - ID: %2 - Weight: %3").arg(Focus->GetName(), ((swPart*)Focus)->mPartData->IsModel() ? tr("N/A") : ((swPart*)Focus)->GetID(), WeightText));

			const swGroup* Group = ((swPart*)Focus)->GetGroup();
			if (Group && !Group->mName.isEmpty())
				Message.append(tr(" in group '%1'").arg(Group->mName));
		}
	}

	mStatusBarLabel->setText(Message);

	UpdateStatusBarPosition();
}

// use to show the focus position or the part being placed
void swMainWindow::UpdateStatusBarPosition()
{
	swModel* ActiveModel = GetActiveModel();
	const swObject* Focus = ActiveModel ? ActiveModel->GetFocusObject() : nullptr;
	swVector3 Position(0.0f, 0.0f, 0.0f);
	bool Placing = false;

	if (ActiveModel)
	{
		const std::vector<swPreviewInsertPartInformation>& PreviewParts = ActiveModel->GetPreviewInsertPartInfo();

		Placing = !PreviewParts.empty();

		if (Placing)
			Position = PreviewParts.back().Transform.GetTranslation();
		else
			ActiveModel->GetFocusPosition(Position);
	}

	// name the focused object
	QString Object;

	if (Placing || (Focus && Focus->IsPart()))
		Object = tr("Part");
	else if (Focus && Focus->IsCamera())
		Object = tr("Camera");
	else if (Focus && Focus->IsLight())
		Object = tr("Light");
	else
		Object = tr("Origin");

	QString Label = tr("%1 X: %2 Y: %3 Z: %4");
	mStatusPositionText = Label.arg(Object, QLocale::system().toString(Position[0], 'f', 2), QLocale::system().toString(Position[1], 'f', 2), QLocale::system().toString(Position[2], 'f', 2));
	UpdateStatusSegments();
}

// use to show the chosen segments
void swMainWindow::UpdateStatusSegments()
{
	// temporary messages cover the selection
	mStatusBarLabel->setVisible((mStatusSegments & SW_STATUS_SEGMENT_SELECTION) && statusBar()->currentMessage().isEmpty());

	const std::pair<QLabel*, std::pair<int, const QString*>> Segments[] =
	{
		{ mStatusViewLabel, { SW_STATUS_SEGMENT_VIEW, &mStatusViewText } },
		{ mStatusPositionLabel, { SW_STATUS_SEGMENT_POSITION, &mStatusPositionText } },
		{ mStatusSnapLabel, { SW_STATUS_SEGMENT_SNAP, &mStatusSnapText } },
		{ mStatusTimeLabel, { SW_STATUS_SEGMENT_STEP, &mStatusTimeText } }
	};

	bool SegmentFirst = true;

	for (const auto& Segment : Segments)
	{
		const bool Visible = (mStatusSegments & Segment.second.first) && !Segment.second.second->isEmpty();
		Segment.first->setVisible(Visible);

		if (!Visible)
			continue;

		Segment.first->setText(SegmentFirst ? *Segment.second.second : QLatin1String("- ") + *Segment.second.second);
		SegmentFirst = false;
	}
}

// use to show the view orientation
void swMainWindow::UpdateViewOrientation(const swCamera* Camera)
{
	float Latitude, Longitude, Distance;
	Camera->GetAngles(Latitude, Longitude, Distance);

	const QString Projection = Camera->GetProjection() == swCameraProjection::Orthographic ? tr("Orthographic") : tr("Perspective");
	const QString Text = tr("View: %1 deg. Lat. / %2 deg. Lon. / %3").arg(QLocale::system().toString(Latitude, 'f', 1), QLocale::system().toString(Longitude, 'f', 1), Projection);

	if (Text == mStatusViewText)
		return;

	mStatusViewText = Text;
	UpdateStatusSegments();
	emit ViewOrientationChanged();
}

void swMainWindow::UpdateSteps(bool Clear, bool UpdateItems)
{
	mStepsWidget->Update(Clear, UpdateItems);

	if (mKeyframesToolBar && mKeyframesToolBar->isVisible())
		mKeyframesWidget->Update();

	emit ModelContentsChanged();
}

void swMainWindow::UpdatePaste(bool Enabled)
{
	if (mActions[SW_EDIT_PASTE])
		mActions[SW_EDIT_PASTE]->setEnabled(Enabled);

	if (mActions[SW_EDIT_PASTE_STEPS])
		mActions[SW_EDIT_PASTE_STEPS]->setEnabled(Enabled);
}

void swMainWindow::UpdateCurrentStep()
{
	swModel* ActiveModel = GetActiveModel();

	if (!ActiveModel)
		return;

	swStep CurrentStep = ActiveModel->GetCurrentStep();
	swStep LastStep = ActiveModel->GetLastStep();

	mActions[SW_VIEW_TIME_FIRST]->setEnabled(CurrentStep != 1);
	mActions[SW_VIEW_TIME_PREVIOUS]->setEnabled(CurrentStep > 1);
	mActions[SW_VIEW_TIME_NEXT]->setEnabled(CurrentStep < SW_STEP_MAXIMUM);
	mActions[SW_VIEW_TIME_LAST]->setEnabled(CurrentStep != LastStep);

	mStatusTimeText = QString(tr("Step %1")).arg(swFormatIntegerLocalized(CurrentStep, locale()));
	UpdateStatusSegments();
}

void swMainWindow::SetAddKeys(bool AddKeys)
{
	QAction* Action = mActions[SW_VIEW_TIME_ADD_KEYS];

	if (Action)
		Action->setChecked(AddKeys);

	mAddKeys = AddKeys;
}

void swMainWindow::UpdateLockSnap()
{
	if (GetRelativeTransform())
		mActions[SW_EDIT_TRANSFORM_RELATIVE]->setChecked(true);
	else
		mActions[SW_EDIT_TRANSFORM_ABSOLUTE]->setChecked(true);

	if (GetSeparateTransform())
		mActions[SW_EDIT_TRANSFORM_SEPARATELY]->setChecked(true);
	else
		mActions[SW_EDIT_TRANSFORM_TOGETHER]->setChecked(true);

	UpdateSnap();
}

void swMainWindow::UpdateSnap()
{
	mActions[SW_EDIT_SNAP_MOVE_TOGGLE]->setChecked(mMoveSnapEnabled);
	mActions[SW_EDIT_SNAP_ANGLE_TOGGLE]->setChecked(mAngleSnapEnabled);
	mActions[SW_EDIT_SNAP_MOVE_XY0 + mMoveXYSnapIndex]->setChecked(true);
	mActions[SW_EDIT_SNAP_MOVE_Z0 + mMoveZSnapIndex]->setChecked(true);
	mActions[SW_EDIT_SNAP_ANGLE0 + mAngleSnapIndex]->setChecked(true);
	mActions[SW_EDIT_SNAP_ORBIT_TOGGLE]->setChecked(mOrbitSnapEnabled);

	// spell out transform and snap settings
	auto MenuText = [this](int CommandId)
	{
		return mActions[CommandId]->text().remove(QLatin1Char('&'));
	};

	const bool MoveSnapped = mMoveSnapEnabled && (mMoveXYSnapIndex || mMoveZSnapIndex);
	const QString Move = MoveSnapped ? tr("%1, %2").arg(MenuText(SW_EDIT_SNAP_MOVE_XY0 + mMoveXYSnapIndex), MenuText(SW_EDIT_SNAP_MOVE_Z0 + mMoveZSnapIndex)) : tr("free");
	const QString Axes = mRelativeTransform ? tr("relative") : tr("absolute");
	const QString Angle = GetAngleSnap() != 0.0f ? tr("%1 deg.").arg(swFormatDoubleLocalized(GetAngleSnap(), locale(), 'g', 6)) : tr("free");
	const QString Pivot = GetSeparateTransform() ? tr("separately") : tr("together");

	mStatusSnapText = tr("Move: %1 - Axes: %2 - Rotate: %3 / %4").arg(Move, Axes, Angle, Pivot);
	UpdateStatusSegments();
	mStatusSnapLabel->setToolTip(tr("Movement snap, rotation snap, transform axes and rotation pivot. Change them with the last buttons of the standard toolbar."));
}

void swMainWindow::UpdateColor()
{
	QPixmap Pixmap(14, 14);
	Pixmap.fill(QColor::fromRgbF(gColorList[mColorIndex].Value[0], gColorList[mColorIndex].Value[1], gColorList[mColorIndex].Value[2]));

	mColorButton->setIcon(Pixmap);
	mColorButton->setText(QString("  ") + gColorList[mColorIndex].Name);

	mColorList->SetCurrentColor(mColorIndex);
}

void swMainWindow::UpdateUndoRedo(const QString& UndoText, const QString& RedoText)
{
	QAction* UndoAction = mActions[SW_EDIT_UNDO];
	QAction* RedoAction = mActions[SW_EDIT_REDO];

	// undo can change keys

	if (mKeyframesToolBar && mKeyframesToolBar->isVisible())
		mKeyframesWidget->Update();

	if (!UndoText.isEmpty())
	{
		UndoAction->setEnabled(true);
		UndoAction->setText(QString(tr("&Undo %1")).arg(UndoText));
	}
	else
	{
		UndoAction->setEnabled(false);
		UndoAction->setText(tr("&Undo"));
	}

	if (!RedoText.isEmpty())
	{
		RedoAction->setEnabled(true);
		RedoAction->setText(QString(tr("&Redo %1")).arg(RedoText));
	}
	else
	{
		RedoAction->setEnabled(false);
		RedoAction->setText(tr("&Redo"));
	}
}

void swMainWindow::ViewFocusReceived()
{
	SetActiveView(qobject_cast<swView*>(sender()));
}

void swMainWindow::FileMenuAboutToShow()
{
	mActions[SW_FILE_MISSING_PARTS]->setEnabled(!GetMissingParts().empty());

	for (int ActionIdx = SW_FILE_RECENT_FIRST; ActionIdx <= SW_FILE_RECENT_LAST; ActionIdx++)
	{
		int FileIdx = ActionIdx - SW_FILE_RECENT_FIRST;
		QAction* Action = mActions[ActionIdx];

		if (!mRecentFiles[FileIdx].isEmpty())
		{
			Action->setText(QString("&%1 %2").arg(QString::number(FileIdx + 1), QDir::toNativeSeparators(mRecentFiles[FileIdx])));
			Action->setVisible(true);
		}
		else
			Action->setVisible(false);
	}

	mActionFileRecentSeparator->setVisible(!mRecentFiles[0].isEmpty());
}

void swMainWindow::CameraMenuAboutToShow()
{
	const std::vector<std::unique_ptr<swCamera>>& Cameras = swGetActiveModel()->GetCameras();
	swView* ActiveView = GetActiveView();
	const swCamera* CurrentCamera = ActiveView ? ActiveView->GetCamera() : nullptr;
	bool CurrentSet = false;

	for (size_t ActionIndex = SW_VIEW_CAMERA_FIRST; ActionIndex <= SW_VIEW_CAMERA_LAST; ActionIndex++)
	{
		QAction* Action = mActions[ActionIndex];
		size_t CameraIndex = ActionIndex - SW_VIEW_CAMERA_FIRST;

		if (CameraIndex < Cameras.size())
		{
			if (CurrentCamera == Cameras[CameraIndex].get())
			{
				Action->setChecked(true);
				CurrentSet = true;
			}

			Action->setText(Cameras[CameraIndex]->GetName());
			Action->setVisible(true);
		}
		else
			Action->setVisible(false);
	}

	if (!CurrentSet)
		mActions[SW_VIEW_CAMERA_NONE]->setChecked(true);
}

void swMainWindow::ProjectionMenuAboutToShow()
{
	swView* ActiveView = GetActiveView();

	if (ActiveView)
	{
		if (ActiveView->GetCamera()->GetProjection() == swCameraProjection::Orthographic)
			mActions[SW_VIEW_PROJECTION_ORTHOGRAPHIC]->setChecked(true);
		else
			mActions[SW_VIEW_PROJECTION_PERSPECTIVE]->setChecked(true);
	}
}

void swMainWindow::UpdateShadingMode()
{
	mActions[SW_VIEW_SHADING_FIRST + static_cast<int>(swGetPreferences().mShadingMode)]->setChecked(true);
	mActions[SW_VIEW_LIGHTING_FIRST + static_cast<int>(swGetPreferences().mLightingStyle)]->setChecked(true);
}

void swMainWindow::UpdateSelectionMode()
{
	switch (mSelectionMode)
	{
	case swSelectionMode::Single:
		mActions[SW_EDIT_SELECTION_SINGLE]->setChecked(true);
		break;

	case swSelectionMode::Part:
		mActions[SW_EDIT_SELECTION_PART]->setChecked(true);
		break;

	case swSelectionMode::Color:
		mActions[SW_EDIT_SELECTION_COLOR]->setChecked(true);
		break;

	case swSelectionMode::PartColor:
		mActions[SW_EDIT_SELECTION_PART_COLOR]->setChecked(true);
		break;
	}
}

void swMainWindow::UpdateModels()
{
	const std::vector<std::unique_ptr<swModel>>& Models = swGetActiveProject()->GetModels();
	swModel* CurrentModel = swGetActiveModel();

	for (size_t ActionIndex = SW_MODEL_FIRST; ActionIndex <= SW_MODEL_LAST; ActionIndex++)
	{
		QAction* Action = mActions[ActionIndex];
		size_t ModelIndex = ActionIndex - SW_MODEL_FIRST;

		if (ModelIndex < Models.size())
		{
			Action->setChecked(CurrentModel == Models[ModelIndex].get());
			Action->setText(QString::fromLatin1("%1%2 %3").arg(ModelIndex < 9 ? QString("&") : QString(), QString::number(ModelIndex + 1), Models[ModelIndex]->GetProperties().mFileName));
			Action->setVisible(true);
		}
		else
			Action->setVisible(false);
	}

	auto HasModel = [&Models](swModel* Model)
	{
		return std::find_if(Models.begin(), Models.end(), [Model](const std::unique_ptr<swModel>& CheckModel) { return CheckModel.get() == Model; }) != Models.end();
	};

	for (int TabIdx = 0; TabIdx < mModelTabWidget->count(); )
	{
		swModelTabWidget* TabWidget = (swModelTabWidget*)mModelTabWidget->widget(TabIdx);
		swModel* Model = TabWidget->GetModel();

		if (!Model)
			TabIdx++;
		else if (HasModel(Model))
		{
			mModelTabWidget->setTabText(TabIdx, Model->GetProperties().mFileName);
			TabIdx++;
		}
		else
			delete TabWidget;
	}

	mPartSelectionWidget->UpdateModels();

	if (mInsertPartData && mInsertPartData->IsModel())
		if (!HasModel(mInsertPartData->GetModel()))
			SetInsertPartData(nullptr);
}

void swMainWindow::UpdateInUseCategory()
{
	mPartSelectionWidget->UpdateInUseCategory();
}

void swMainWindow::UpdateCategories()
{
	mPartSelectionWidget->UpdateCategories();
}

void swMainWindow::UpdateTitle()
{
	setWindowModified(swGetActiveProject()->IsModified());

	if (mInstructionsDialog)
		mInstructionsDialog->setWindowModified(isWindowModified());

	setWindowFilePath(swGetActiveProject()->GetTitle());

	// unsaved changes after a space, kde style

	setWindowTitle(isWindowModified() ? swGetActiveProject()->GetTitle() + QLatin1String(" *") : swGetActiveProject()->GetTitle());

	// unsaved model has no directory
	mActions[SW_VIEW_TERMINAL_OPEN_MODEL_DIRECTORY]->setEnabled(!swGetActiveProject()->GetFileName().isEmpty());

	if (swGetPreferences().mTerminalFollowModel)
		UpdateTerminalDirectory(false);
}

void swMainWindow::UpdateModified(bool Modified)
{
	setWindowModified(Modified);
	setWindowTitle(Modified ? swGetActiveProject()->GetTitle() + QLatin1String(" *") : swGetActiveProject()->GetTitle());

	if (mInstructionsDialog)
		mInstructionsDialog->setWindowModified(Modified);
}

void swMainWindow::UpdateShortcuts()
{
	for (int ActionIdx = 0; ActionIdx < SW_COMMAND_COUNT; ActionIdx++)
		mActions[ActionIdx]->setShortcut(QKeySequence(gKeyboardShortcuts.mShortcuts[ActionIdx]));
}

// open a joint the way the joints panel does
void swMainWindow::OpenJoint(const QString& ModelName, int Index, int Joint)
{
	if (mJointsWidget)
		mJointsWidget->SelectJoint(ModelName, Index, Joint);
}
