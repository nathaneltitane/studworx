#pragma once

#include "sw_math.h"
#include "sw_types_asset.h"
#include "sw_commands.h"
#include "sw_object_property.h"
#include "sw_result.h"
#include "sw_connectivity.h"

enum class swGeometryBoundsMode
{
	IncludeFallback,
	AvailableOnly
};

enum class swImageBackground
{
	Default,
	Transparent,
	Opaque
};

enum class swPartsListSort
{
	Color,
	Name,
	PartId
};

// The parts line up in rows or columns.
enum class swPartsListLayout
{
	Rows,
	Columns
};

// The edge the parts line up on.
enum class swPartsListAlignment
{
	Start,
	Center,
	End
};

enum class swExplodeAnchor
{
	Focused,
	First,
	Last,
	Count
};

struct swExplodeSettings
{
	swExplodeAnchor Anchor = swExplodeAnchor::Focused;
	swVector3 Spread = swVector3(2.0f, 2.0f, 2.0f);
	bool SelectedOnly = false;
	bool ShowLines = true;
};

enum class swCameraProjection;
enum class swCutawayShape;
struct swImageTurntable;

struct swKeyFrameEdit
{
	swObject* Object;
	swObjectPropertyId PropertyId;
	swStep RemoveStep;
	swStep AddStep;
};

struct swImageFraming;
struct swInstructionsBoxStyle;
struct swSetInventoryItem;
struct swModelHistoryEditState;
struct swGroupHistoryState;
struct swPartHistoryState;
struct swPartJoint;
struct swCameraHistoryState;
struct swLightHistoryState;
template<typename StateType> struct swObjectHistory;
class swModelHistory;
class swModelHistorySelect;
class swModelHistoryEdit;
class swModelHistoryProperties;
enum class swModelHistoryEditMerge;

#define SW_SELECTION_NO_PARTS                0x0001 // No parts in model
#define SW_SELECTION_PART                    0x0002 // At least 1 part selected
#define SW_SELECTION_CAMERA                   0x0004 // At least 1 camera selected
#define SW_SELECTION_LIGHT                    0x0008 // At least 1 light selected
#define SW_SELECTION_SELECTED                 0x0010 // At least 1 object selected
#define SW_SELECTION_UNSELECTED               0x0020 // At least 1 part unselected
#define SW_SELECTION_HIDDEN                   0x0040 // At least one part hidden
#define SW_SELECTION_HIDDEN_SELECTED          0x0080 // At least one part selected is hidden
#define SW_SELECTION_VISIBLE_SELECTED         0x0100 // At least one part selected is not hidden
#define SW_SELECTION_GROUPED                  0x0200 // At least one part selected is grouped
#define SW_SELECTION_FOCUS_GROUPED            0x0400 // Focused part is grouped
#define SW_SELECTION_CAN_GROUP                0x0800 // Can make a new group
#define SW_SELECTION_MODEL_SELECTED           0x1000 // At least one model reference is selected
#define SW_SELECTION_CAN_ADD_CONTROL_POINT    0x2000 // Can add control points to focused part
#define SW_SELECTION_CAN_REMOVE_CONTROL_POINT 0x4000 // Can remove control points from focused part
#define SW_SELECTION_TRAIN_TRACK_VISIBLE      0x8000 // Focused part has train track connections
#define SW_SELECTION_CAN_CLAMP_TANGENT       0x10000 // Focused control point is a middle one
#define SW_SELECTION_TANGENT_CLAMPED         0x20000 // Focused control point turns along the path
#define SW_SELECTION_CONTROL_POINT_FOCUSED   0x40000 // A control point is focused

enum class swSelectionMode
{
	Single,
	Part,
	Color,
	PartColor
};

enum class swTransformType
{
	First,
	AbsoluteTranslation = First,
	RelativeTranslation,
	AbsoluteRotation,
	RelativeRotation,
	Count
};

enum class swModelTransformFlag
{
	None = 0,
	Relative = 1 << 0,
	RotatePivotPoint = 1 << 1,
	Checkpoint = 1 << 2,
	FirstMove = 1 << 3,
	JointFree = 1 << 4
};

Q_DECLARE_FLAGS(swModelTransformFlags, swModelTransformFlag)
Q_DECLARE_OPERATORS_FOR_FLAGS(swModelTransformFlags)

struct swInsertPartInformation
{
	swPartData* PartData;
	swMatrix44 Transform;
	int ColorIndex;
};

// Stored insertion previews own their definitions; swInsertPartInformation remains borrowed.
struct swPreviewInsertPartInformation
{
	explicit swPreviewInsertPartInformation(const swInsertPartInformation& Info)
		: PartData(Info.PartData), Transform(Info.Transform), ColorIndex(Info.ColorIndex)
	{
	}

	swPartDataReference PartData;
	swMatrix44 Transform;
	int ColorIndex;
};

struct swModelPartRename
{
	swPartData* PartData;
	QString OldName;
	QString NewName;
};

struct swModelAssetSourceState
{
	std::vector<QString> Directories;
	bool PreferCurrentDirectory;
};

enum class swStepViewMode
{
	Relative,
	Absolute,
	Add,
	End
};

// The view rotation of a step.
struct swStepView
{
	swStepViewMode Mode = swStepViewMode::Relative;
	swVector3 Angles = swVector3(0.0f, 0.0f, 0.0f);

	bool operator==(const swStepView& Other) const
	{
		return Mode == Other.Mode && Angles == Other.Angles;
	}

	bool operator!=(const swStepView& Other) const
	{
		return !(*this == Other);
	}
};

// step view angles about the ldraw axes

inline swMatrix44 swGetStepViewRotation(const swVector3& Angles)
{
	const swMatrix44 Rotation = swMultiply(swMultiply(swMatrix44RotationX(Angles.x * SW_DEGREES_TO_RADIANS), swMatrix44RotationY(Angles.y * SW_DEGREES_TO_RADIANS)), swMatrix44RotationZ(Angles.z * SW_DEGREES_TO_RADIANS));

	return swMatrix44LDrawToStudWorx(Rotation);
}

// relative from home, absolute from front

inline void swGetStepViewBase(swStepViewMode Mode, swVector3& Direction, swVector3& Up)
{
	if (Mode == swStepViewMode::Absolute)
	{
		Direction = swVector3(0.0f, -1.0f, 0.0f);
		Up = swVector3(0.0f, 0.0f, 1.0f);
	}
	else
	{
		Direction = swNormalize(swVector3(375.0f, -375.0f, 187.5f));
		Up = swNormalize(swVector3(0.2357f, -0.2357f, 0.94281f));
	}
}

// model turn equals camera turn

inline void swGetStepViewCamera(swStepViewMode Mode, const swVector3& Angles, swVector3& Direction, swVector3& Up)
{
	swGetStepViewBase(Mode, Direction, Up);

	const swMatrix44 Inverse = swMatrix44Transpose(swGetStepViewRotation(Angles));

	Direction = swNormalize(swMultiply30(Direction, Inverse));
	Up = swNormalize(swMultiply30(Up, Inverse));
}

// angles of a camera frame

inline swVector3 swGetStepViewAngles(swStepViewMode Mode, const swVector3& CameraDirection, const swVector3& CameraUp)
{
	swVector3 BaseDirection, BaseUp;
	swGetStepViewBase(Mode, BaseDirection, BaseUp);

	const swVector3 Direction = swNormalize(CameraDirection);
	const swVector3 Right = swNormalize(swCross(CameraUp, Direction));
	const swVector3 Up = swCross(Direction, Right);
	const swVector3 BaseRight = swNormalize(swCross(BaseUp, BaseDirection));

	// home up is not square, straighten it like the camera does

	const swVector3 BaseUpSquare = swCross(BaseDirection, BaseRight);

	// frame against the base view

	const swMatrix44 Base(swVector4(BaseRight, 0.0f), swVector4(BaseUpSquare, 0.0f), swVector4(BaseDirection, 0.0f), swVector4(0.0f, 0.0f, 0.0f, 1.0f));
	const swMatrix44 Current(swVector4(Right, 0.0f), swVector4(Up, 0.0f), swVector4(Direction, 0.0f), swVector4(0.0f, 0.0f, 0.0f, 1.0f));
	const swMatrix44 Rotation = swMatrix44StudWorxToLDraw(swMultiply(swMatrix44Transpose(Base), Current));

	float X, Y, Z;
	const float SinY = swClamp(-Rotation[0][2], -1.0f, 1.0f);
	Y = asinf(SinY);

	if (fabsf(SinY) < 0.9999f)
	{
		X = atan2f(Rotation[1][2], Rotation[2][2]);
		Z = atan2f(Rotation[0][1], Rotation[0][0]);
	}
	else
	{
		X = atan2f(-Rotation[2][1], Rotation[1][1]);
		Z = 0.0f;
	}

	auto Round = [](float Radians)
	{
		return qRound(Radians * SW_RADIANS_TO_DEGREES * 100.0f) / 100.0f;
	};

	return swVector3(Round(X), Round(Y), Round(Z));
}

class swModelProperties
{
public:
	void LoadDefaults();
	void SaveDefaults();

	bool operator==(const swModelProperties& Properties) const
	{
		if (mFileName != Properties.mFileName || mModelName != Properties.mModelName || mAuthor != Properties.mAuthor ||
			mDescription != Properties.mDescription || mComments != Properties.mComments ||
			mProductId != Properties.mProductId || mVersion != Properties.mVersion || mPublicationDate != Properties.mPublicationDate ||
			mUrl != Properties.mUrl || mContact != Properties.mContact || mNotice != Properties.mNotice || mCopyright != Properties.mCopyright)
			return false;

		if (mAmbientColor != Properties.mAmbientColor)
			return false;

		if (mStepViews != Properties.mStepViews)
			return false;

		return true;
	}

	bool operator!=(const swModelProperties& Properties) const
	{
		return !(*this == Properties);
	}

	void SaveLDraw(QTextStream& Stream) const;
	bool ParseLDrawHeader(QString Line, bool FirstLine);
	void ParseLDrawLine(QTextStream& Stream);

	QString mFileName;
	QString mDescription;
	QString mModelName;
	QString mAuthor;
	QString mComments;
	QString mProductId;
	QString mVersion;
	QString mPublicationDate;
	QString mUrl;
	QString mContact;
	QString mNotice;
	QString mCopyright;

	swVector3 mAmbientColor;
	std::map<swStep, swStepView> mStepViews;
};

class swPOVRayOptions
{
public:
	void ParseLDrawLine(QTextStream& LineStream);
	void SaveLDraw(QTextStream& Stream) const;

	bool UseLGEO = false;
	bool ExcludeFloor = false;
	bool ExcludeBackground = false;
	bool NoReflection = false;
	bool NoShadow = false;
	int FloorAxis = 1;
	std::optional<float> FloorAmbient;
	std::optional<float> FloorDiffuse;
	std::optional<swVector3> FloorColor;
	QString HeaderIncludeFile;
	QString FooterIncludeFile;
};

// Joint rotation of a placed submodel, by model file and part index.
struct swJointAngle
{
	QString Model;
	int Index = 0;
	swVector3 Rotation = swVector3(0.0f, 0.0f, 0.0f);
	int Joint = 0;
};

struct swPose
{
	QString Name;
	std::vector<swJointAngle> Joints;
};

struct swModelHistoryEntry
{
	std::vector<std::unique_ptr<swModelHistory>> HistorySequence;
	QString Description;
	quint64 Revision = 0;
};

// a joint shown as a ring in the view
struct swJointRing
{
	std::vector<const swPart*> Chain;
	const swModel* Owner = nullptr;
	size_t PartIndex = 0;
	size_t Joint = 0;
	swVector3 Pivot;
	swVector3 Axis;
	bool Ball = false;
	bool Locked = false;
};

class swModel
{
public:
	swModel(const QString& FileName, Project* Project, bool Preview);
	~swModel();

	swModel(const swModel&) = delete;
	swModel(swModel&&) = delete;
	swModel& operator=(const swModel&) = delete;
	swModel& operator=(swModel&&) = delete;

	Project* GetProject() const
	{
		return mProject;
	}

	void SetProject(Project* Project);
	void PreserveAssetSourceDirectory(const QString& Directory, bool PreferCurrentDirectory);
	swModelAssetSourceState GetAssetSourceState() const;
	void RestoreAssetSourceState(const swModelAssetSourceState& State);
	std::vector<QString> GetAssetSearchDirectories() const;

	bool IsActive() const
	{
		return mActive;
	}

	bool IsModified() const;
	void SetSaved();
	quint64 GetCurrentHistoryRevision() const;

	bool GetPartWorldMatrix(swPart* Part, swMatrix44& ParentWorldMatrix) const;
	bool IncludesModel(const swModel* Model) const;
	bool HasMissingParts() const;
	void CreatePartData(Project* Project);
	bool RebindPartData(swPartData* Previous, swPartData* Replacement);
	void UpdatePartData(std::vector<swModel*>& UpdatedModels);
	void QueueMeshBuild();
	void UpdateAllViews() const;
	void RefreshPreview() const;
	std::vector<swPartDataReference> GetRequiredPartData() const;
	std::vector<swPart*> GetRequiredSynthParts() const;
	void WaitForAssets() const;
	swResult<void> EnsureAssetsReady() const;

	swPartData* GetPartData() const
	{
		return mPartData.Get();
	}

	const std::vector<std::unique_ptr<swPart>>& GetParts() const
	{
		return mParts;
	}

	const std::vector<std::unique_ptr<swCamera>>& GetCameras() const
	{
		return mCameras;
	}

	const std::vector<std::unique_ptr<swLight>>& GetLights() const
	{
		return mLights;
	}

	const std::vector<std::unique_ptr<swGroup>>& GetGroups() const
	{
		return mGroups;
	}

	const swModelProperties& GetProperties() const
	{
		return mProperties;
	}

	const swPOVRayOptions& GetPOVRayOptions() const
	{
		return mPOVRayOptions;
	}

	void SetFileName(const QString& FileName)
	{
		if (mProperties.mModelName == mProperties.mFileName)
			mProperties.mModelName = FileName;
		mProperties.mFileName = FileName;
	}

	const QString& GetFileName() const
	{
		return mProperties.mFileName;
	}

	void SetDescription(const QString& Description)
	{
		mProperties.mDescription = Description;
	}

	const QStringList& GetFileLines() const
	{
		return mFileLines;
	}

	// The instructions meta commands.
	const QStringList& GetInstructionLines() const
	{
		return mInstructionLines;
	}

	void SetInstructionLines(const QStringList& InstructionLines)
	{
		mInstructionLines = InstructionLines;
	}

	// Saved poses of the joints in this model.
	const std::vector<swPose>& GetPoses() const
	{
		return mPoses;
	}

	void SetPoses(const std::vector<swPose>& Poses)
	{
		mPoses = Poses;
	}

	swPose GetCurrentPose(const QString& Name) const;
	void ApplyPoseBlend(const swPose& From, const swPose& To, float Fraction);
	void RecallPoseAction(swModel* Owner, const swPose& Pose);
	static void DistributePoses(const std::vector<std::unique_ptr<swModel>>& Models);

	// Joint tools, true when a drag starts.
	void SetJointPick(bool Pick);
	void SetJointRotate(bool Rotate);
	void UpdateJointRotate();
	void SetJointFocus(bool Focus = true);
	void EndJointFocus();
	bool IsJointFocused() const
	{
		return mJointFocus || mJointRotate || mJointOverview;
	}
	bool IsJointOverview() const
	{
		return mJointOverview;
	}
	void SetJointOverview();
	size_t GetJointLastUsed(const swPart* Part) const;
	void StartJointMode(swPart* Part);
	std::vector<swJointRing> GetJointRings() const;
	void AddJointRingHighlight(swScene* Scene, const swMatrix44& Transform, const swJointRing& Ring) const;
	int FindJointRingPart(const swVector3& Start, const swVector3& End);
	swPart* GetRotateJoint() const;
	bool RotateJoint(swPart* Part, const swMatrix33& WorldRotation);
	void TurnJointGroup(swPart* Joint, const swMatrix44& Before);
	bool TurnJointFree(swPart* Joint, const swMatrix33& WorldRotation);
	bool IsJointPick() const
	{
		return mJointPick;
	}
	std::vector<swPart*> TakeJointSetPath()
	{
		return std::exchange(mJointSetPath, {});
	}
	std::vector<swPart*> GetSubmodelPath(const swVector3& Start, const swVector3& End);
	bool JointsToolClicked(const swVector3& Start, const swVector3& End, const swVector3& Right, const swVector3& Up);
	void UpdateJointsTool(float DeltaX, float DeltaY);
	void EndJointsTool(bool Accept);
	swPart* GetJointPart() const;
	size_t GetJointIndex() const;
	void SetJointIndex(const swPart* Part, size_t Index)
	{
		mJointIndexPart = Part;
		mJointIndex = Index;

		// last used joint of each part
		mJointMemory[Part] = Index;
	}
	bool UpdateJointHover(const swVector3& Start, const swVector3& End);
	void AddJointHighlight(swScene* Scene, const swMatrix44& Transform) const;
	void AddHoverOutline(swScene* Scene, const swMatrix44& Transform, std::vector<const swPart*> Chain) const;
	void AddPartsHoverOutline(swScene* Scene, const swMatrix44& Transform, const std::vector<const swPart*>& Parts) const;
	void SetJointAxisAction(swPart* Part, int Axis);
	void SetJointLockAction(swPart* Part, size_t Index, bool Locked);
	bool IsJointLocked() const;
	void AddJointAction(swPart* Part, const swPartJoint& Joint);
	void ClearJointAction(swPart* Part, size_t Index);
	void ClearJointsAction(swPart* Part);

	bool HasDirectGeometry() const
	{
		return mHasDirectGeometry;
	}

	swStep GetLastStep() const;

	swStep GetCurrentStep() const
	{
		return mCurrentStep;
	}

	void SetActive(bool Active);
	void CalculateStep(swStep Step);
	void SetCurrentStep(swStep Step);
	void SetTemporaryStep(swStep Step)
	{
		mCurrentStep = Step;
		CalculateStep(Step);
	}

	void ShowFirstStep();
	void ShowLastStep();
	void ShowPreviousStep();
	void ShowNextStep();
	void InsertStepAction(swStep Step);
	void ShiftStepViews(swStep Step, int Offset);
	void SetStepView(swStep Step, const std::optional<swStepView>& StepView);
	std::optional<swStepView> GetEffectiveStepView(swStep Step) const;
	void RemoveStepAction(swStep Step);

	void LoadEditHistoryState(const swModelHistoryEditState& HistoryState);
	void LoadModelPropertiesState(const swModelProperties& ModelProperties);

	swPart* AddPart(swPartData* PartData, quint32 Section);
	void AddPart(std::unique_ptr<swPart> Part, size_t PartIndex);
	void DeleteSelectedObjects();
	void ResetSelectedPartsPivotPoint();
	void RemoveSelectedObjectsKeyFrames();
	void InsertControlPoint();
	void RemoveFocusedControlPoint();
	void ToggleFocusedControlPointTangent();
	void AlignFocusedControlPointTangent();
	void AlignFocusedControlPointAxis(const swVector3& Axis);
	void FocusNextTrainTrack();
	void FocusPreviousTrainTrack();
	void RotateFocusedTrainTrack(int Direction);
	void ShowSelectedPartsEarlier();
	void ShowSelectedPartsLater();
	void InsertStepAndMoveSelectedParts(swStep Step);
	void SetPartSteps(const std::vector<std::pair<swPart*, swStep>>& PartSteps);
	void RenameParts(const std::vector<swModelPartRename>& Renames);

	void MoveSelectionToModel(swModel* Model);
	void InlineSelectedModels();
	void FlattenModel();

	swGroup* AddGroup(const QString& Prefix, swGroup* Parent);
	swGroup* GetGroup(const QString& Name, bool CreateIfMissing);
	void GroupSelection();
	void UngroupSelection();
	void AddSelectedPartsToGroup();
	void RemoveFocusPartFromGroup();
	void ShowEditGroupsDialog();

	void SaveLDraw(QTextStream& Stream, bool SelectedOnly, swStep LastStep) const;
	void LoadLDraw(QIODevice& Device, Project* Project);
	void ReadPoseLine(const QString& Line);
	bool LoadBinary(swFile* File);
	bool LoadLDD(const QString& FileData);
	bool LoadInventory(const std::vector<swSetInventoryItem>& SetInventory);
	void Merge(std::unique_ptr<swModel> Other);

	void SetMinifigure(const swMinifigure& Minifigure);
	void SetPreviewPartData(swPartData* PartData, int ColorIndex);

	swResult<void> Cut();
	swResult<void> Copy();
	swResult<void> Paste(bool PasteToCurrentStep);
	void DuplicateSelectedParts();
	void PaintSelectedParts();
	void UpdateTrainTrackConnections(swPart* TrackPart, bool IgnoreSelected) const;
	void UpdateSelectedPartsTrainTrackConnections();
	void SetPreviewInsertPartInfo(std::vector<swInsertPartInformation>&& PreviewInsertPartInfo);

	const std::vector<swPreviewInsertPartInformation>& GetPreviewInsertPartInfo() const
	{
		return mPreviewInsertPartInfo;
	}

	void GetScene(swScene* Scene, const swCamera* ViewCamera, bool AllowHighlight, bool AllowFade) const;
	void AddSubModelRenderMeshes(swScene* Scene, const swMatrix44& WorldMatrix, int DefaultColorIndex, swRenderMeshState RenderMeshState, bool ParentActive) const;
	QImage GetStepImage(bool Zoom, int Width, int Height, swStep Step, swImageBackground Background = swImageBackground::Default, swCamera* Camera = nullptr);

	// Empty inventories give a null image.
	swResult<QImage> GetPartsListImage(int MaxWidth, int ThumbnailSize, swStep Step, quint32 BackgroundColor, QFont Font, QColor TextColor, bool KeepMissingParts, bool ShowCounts = true, swPartsListSort Sort = swPartsListSort::Color, swPartsListLayout Layout = swPartsListLayout::Rows, swPartsListAlignment Alignment = swPartsListAlignment::End, int MaxHeight = INT_MAX, float Scale = 1.0f, bool ShowPartIds = false, int CountPlacement = 21, std::vector<QRect>* CountRects = nullptr, const swInstructionsBoxStyle* CountBox = nullptr) const;
	swResult<void> SaveStepImages(const QString& BaseName, bool AddStepSuffix, bool Zoom, int Width, int Height, swStep Start, swStep End, swImageBackground Background, const QColor& BackgroundColor = QColor());

	// Frames turn the active view around the model center.
	QImage GetFramedImage(int Width, int Height, swStep Step, swStep LastStep, swImageBackground Background, const swImageFraming& Framing, const swImageTurntable& Turntable, int Frame);
	swResult<void> SaveFramedImages(const QString& BaseName, bool AddStepSuffix, int Width, int Height, swStep Start, swStep End, swImageBackground Background, const swImageFraming& Framing, const swImageTurntable& Turntable);

	void RayTest(swObjectRayTest& ObjectRayTest) const;
	void BoxTest(swObjectBoxTest& ObjectBoxTest) const;
	bool SubModelMinIntersectDist(const swVector3& WorldStart, const swVector3& WorldEnd, float& MinDistance, swPartRayTest& PartRayTest) const;
	bool SubModelBoxTest(const swVector4 Planes[6]) const;
	void SubModelCompareBoundingBox(const swMatrix44& WorldMatrix, swVector3& Min, swVector3& Max) const;
	void SubModelAddBoundingBoxPoints(const swMatrix44& WorldMatrix, std::vector<swVector3>& Points, swGeometryBoundsMode Mode) const;

	bool HasParts() const
	{
		return !mParts.empty();
	}

	bool AnyPartsSelected() const;
	bool AnyObjectsSelected() const;
	swModel* GetFirstSelectedSubmodel() const;
	void GetSubModels(std::set<swModel*>& SubModels) const;
	bool GetMoveRotateTransform(swVector3& Center, swMatrix33& RelativeRotation) const;
	bool CanRotateSelection() const;
	bool GetPartFocusOrSelectionCenter(swVector3& Center) const;
	swVector3 GetSelectionOrModelCenter() const;
	bool GetFocusPosition(swVector3& Position) const;
	swObject* GetFocusObject() const;
	bool GetSelectionCenter(swVector3& Center) const;
	swBoundingBox GetAllPartsBoundingBox() const;
	bool GetVisiblePartsBoundingBox(swVector3& Min, swVector3& Max) const;
	std::vector<swVector3> GetPartsBoundingBoxPoints(swGeometryBoundsMode Mode) const;
	void GetPartsList(int DefaultColorIndex, bool ScanSubModels, bool AddSubModels, swPartsList& PartsList) const;
	void GetPartsListForStep(swStep Step, int DefaultColorIndex, swPartsList& PartsList, bool Cumulative) const;
	void GetModelParts(const swMatrix44& WorldMatrix, int DefaultColorIndex, std::vector<swModelPartsEntry>& ModelParts) const;
	void GetSelectionInformation(int* Flags, std::vector<swObject*>& Selection, swObject** Focus) const;

	void ClearSelectionAction();
	void SetSelectionAndFocusAction(const std::vector<swObject*>& Selection, swObject* Focus, quint32 Section, swSelectionMode SelectionMode);
	void FocusOrDeselectObjectAction(swObject* Object, uint32_t Section, swSelectionMode SelectionMode);
	void SelectAllPartsAction();
	void InvertPartSelectionAction();
	void SelectConnectedPartsAction(bool AllConnected);
	void AddToSelectionAction(const std::vector<swObject*>& Objects);
	void RemoveFromSelectionAction(const std::vector<swObject*>& Objects);

	void HideSelectedParts();
	void HideUnselectedParts();
	void UnhideSelectedParts();
	void UnhideAllParts();

	void FindReplacePart(bool SearchForward, bool FindAll, bool Replace);
	int ReplacePartData(const std::map<swPartData*, swPartData*>& Replacements);

	bool UndoAction();
	void RedoAction();

	swVector3 SnapPosition(const swVector3& Delta) const;
	swVector3 SnapRotation(const swVector3& Delta) const;
	swMatrix33 GetRelativeRotation() const;

	const swVector3& GetMouseToolDistance() const
	{
		return mMouseToolDistance;
	}

	bool GetMouseToolMovePositions(swVector3& Start, swVector3& End) const
	{
		if (!mMouseToolMovePositionValid)
			return false;

		Start = mMouseToolMoveStartPosition;
		End = mMouseToolMoveEndPosition;

		return true;
	}

	void BeginMouseTool(swTool Tool, swView* View);
	void EndMouseTool(swTool Tool, swView* View, bool Accept);
	bool InsertPartToolClicked();
	void InsertCameraToolClicked(const swVector3& Position);
	void InsertLightToolClicked(const swVector3& Position, swLightType LightType);
	void UpdateMoveTool(const swVector3& Distance, bool AllowRelative, bool AlternateButtonDrag);
	void UpdateFreeMoveTool(swPart* MousePart, const swMatrix44& StartTransform, const swMatrix44& NewTransform, bool IsConnection, bool AlternateButtonDrag);
	void ConnectSelectedObjects(swPart* Part, const swMatrix44& NewTransform);

	// Moves the focused control point.
	void UpdateControlPointDragTool(swPart* Part, const swVector3& Position, const swVector3* Point = nullptr);
	void UpdateRotateTool(const swVector3& Axis, float Angle, bool AlternateButtonDrag, bool Relative, bool JointFree);
	void UpdateRotateTool(const swMatrix33& RotationMatrix, bool AlternateButtonDrag, bool Relative, bool JointFree);
	void UpdateScaleTool(const float Scale);
	void EraseToolClicked(swObject* Object);
	void PaintToolClicked(swObject* Object);
	void ColorPickerToolClicked(const swObject* Object);
	void UpdateZoomTool(swCamera* Camera, float Mouse);
	void UpdatePanTool(swCamera* Camera, const swVector3& Distance);
	void UpdateOrbitTool(swCamera* Camera, float MouseX, float MouseY);
	void UpdateRollTool(swCamera* Camera, float Mouse);
	void ZoomRegionToolClicked(swView* View, float AspectRatio, const swVector3& Position, const swVector3& TargetPosition, const swVector3* Corners);
	void LookAt(swCamera* Camera);
	void MoveCamera(swCamera* Camera, const swVector3& Direction);
	void ZoomExtents(swCamera* Camera, float Aspect, const swMatrix44& WorldMatrix, swGeometryBoundsMode Mode, bool AdjustFarPlane, bool Orbit);
	void Zoom(swCamera* Camera, float Amount);

	void MoveSelectedObjects(const swVector3& Distance, swModelTransformFlags Flags, swModelHistoryEditMerge ModelHistoryEditMerge)
	{
		MoveSelectedObjects(Distance, Distance, Flags, ModelHistoryEditMerge);
	}

	void MoveSelectedObjects(const swVector3& PartDistance, const swVector3& ObjectDistance, swModelTransformFlags Flags, swModelHistoryEditMerge ModelHistoryEditMerge);
	void RotateSelectedObjects(const swVector3& Angles, swModelTransformFlags Flags, swModelHistoryEditMerge ModelHistoryEditMerge);
	void RotateSelectedObjects(const swMatrix33& RotationMatrix, swModelTransformFlags Flags, swModelHistoryEditMerge ModelHistoryEditMerge);
	void ScaleSelectedParts(const float Scale);
	void TransformSelectedObjects(swTransformType TransformType, const swVector3& Transform);
	void SetObjectsKeyFrame(const std::vector<swObject*>& Objects, swObjectPropertyId PropertyId, bool KeyFrame);
	void EditKeyFrames(const std::vector<swKeyFrameEdit>& Edits, const QString& Description);
	void SetSelectedPartsColorIndex(int ColorIndex);
	void SetSelectedPartsStepShow(swStep Step);
	void SetSelectedPartsStepHide(swStep Step);

	void SetObjectsProperty(const std::vector<swObject*>& Objects, swObjectPropertyId PropertyId, QVariant Value);
	void BeginPropertyEdit(swObjectPropertyId PropertyId);
	void EndPropertyEdit(swObjectPropertyId PropertyId, bool Accept);

	void SetCameraProjection(swCamera* Camera, swCameraProjection CameraProjection);

	void ShowPropertiesDialog();
	void ShowArrayDialog();
	swPart* GetExplodeAnchor(swExplodeAnchor Anchor) const;
	void Explode(const swExplodeSettings& Settings);
	bool SaveExplodedCopy(const swExplodeSettings& Settings);
	void CollapseExplode();
	void CollapseExplodeAction();
	bool IsExplodeFlattened() const;

	bool IsExploded() const
	{
		return mExploded;
	}

	const std::vector<swVector3>& GetExplodeLines() const
	{
		return mExplodeLines;
	}

	void AddMinifigure(const swMinifigure& Minifigure);
	void UpdateInterface();

	// cutaway of the views, kept with the file
	swCutawayShape mCutawayShape{};
	swVector3 mCutawayCenter;
	swVector3 mCutawayNormal;
	float mCutawaySize = 0.0f;

	// Collects the placed shapes of a part and its submodels.
	static void AddPartShapes(const swPart* Part, const swMatrix44& Transform, swConnectionShapes& Shapes);

protected:
	swResult<QImage> RenderStepImageWithReadyAssets(bool Zoom, int Width, int Height, swStep Step, swCamera* OutputCamera, swImageBackground Background);
	void CollectImagePoints(swStep FitStep, std::vector<swVector3>& Points) const;
	void ApplyImagePose(const std::vector<swPose>& Poses, const swImageTurntable& Turntable, int Frame);
	void CollectPoseImagePoints(swModel* Main, const std::vector<swPose>& Poses, const swImageTurntable& Turntable, swStep FitStep, std::vector<swVector3>& Points) const;
	void SetImageCamera(swCamera* Camera, const swCamera* BaseCamera, const swImageFraming& Framing, const swImageTurntable& Turntable, int Frame, swStep Step, swStep LastStep, float Aspect, const std::vector<swVector3>* FitPoints = nullptr) const;

	void DeleteModel();

	std::unordered_map<uint32_t, swGroup*> RestoreGroups(const swObjectHistory<swGroupHistoryState>& History);
	void RestoreParts(const swObjectHistory<swPartHistoryState>& History, const std::unordered_map<uint32_t, swGroup*>& GroupsById);
	void RestoreCameras(const swObjectHistory<swCameraHistoryState>& History);
	void RestoreLights(const swObjectHistory<swLightHistoryState>& History);

	void AddSelectionHistory(std::function<void()> Callback);
	void ClearSelection();
	void SetFocus(swObject* FocusObject, uint32_t FocusSection, swSelectionMode SelectionMode);
	void SetSelectionAndFocus(const std::vector<swObject*>& Objects, swObject* FocusObject, uint32_t FocusSection, swSelectionMode SelectionMode);
	void SelectAllParts();
	void InvertPartSelection();
	std::vector<swObject*> FindConnectedParts(bool AllConnected) const;

	// Seats a dropped end on a connection.
	bool SnapControlPointToConnection(swPart* Part, quint32 ControlPointIndex) const;

	// Finds the seat of an end control point.
	bool FindControlPointSeat(const swPart* Part, quint32 ControlPointIndex, swMatrix44& SeatTransform, swVector3* SurfacePosition = nullptr, swVector3* SurfaceNormal = nullptr, const swVector3* Point = nullptr) const;

	// Marks ends sitting on a connection.
	void UpdateControlPointSeats();

	// Seats the ends of moved flexible parts.
	void SnapSelectedControlPointsToConnections();

	// Tells if an end faces along its seat.
	static bool IsControlPointOnSeat(const swMatrix44& ControlPointTransform, const swMatrix44& SeatTransform);
	void AddToSelection(const std::vector<swObject*>& Objects);
	void RemoveFromSelection(const std::vector<swObject*>& Objects);
	void BeginEditHistory();
	void BeginMergeableEditHistory(swModelHistoryEditMerge ModelHistoryEditMerge, swObjectPropertyId PropertyId);
	void EndEditHistory();
	bool FlattenSubModels(bool SelectedOnly, swPart*& Anchor, std::vector<swObject*>& Selection);
	void SetModelProperties(const swModelProperties& ModelProperties);

	// Joint edits cover every model.
	void BeginJointsEdit();
	void EndJointsEdit(const QString& Description, bool Accept);
	bool JointsRayTest(const swVector3& Start, const swVector3& End, float& Distance, std::vector<std::pair<swModel*, swPart*>>& Chain, std::vector<std::pair<swModel*, swPart*>>& Hit);

	void RunHistorySequence(const std::vector<std::unique_ptr<swModelHistory>>& HistorySequence, bool Apply);
	void BeginHistorySequence();
	void EndHistorySequence(const QString& Description);
	void DiscardHistorySequence();
	void RevertHistorySequence();
	void RemoveFirstUndoIfUnchanged();

	QString GetGroupName(const QString& Prefix);
	void RemoveEmptyGroups();
	bool RemoveSelectedObjects();
	void RemoveCameraFromViews(swCamera* Camera);

	std::vector<swObject*> GetSelectionModeParts(swSelectionMode SelectionMode, const swPart* SelectedPart) const;
	void DeselectAllObjects();
	void SetFocusedObject(swObject* FocusObject, uint32_t FocusSection, swSelectionMode SelectionMode);
	void SetObjectsSelected(const std::vector<swObject*>& Objects, bool Selected);
	void SelectGroup(swGroup* TopGroup, bool Select);

	size_t AddPart(swPart* Part);
	void InsertStep(swStep Step);

	swPOVRayOptions mPOVRayOptions;
	swModelProperties mProperties;
	Project* mProject;

	// Search roots kept across moves.
	std::vector<QString> mAssetSourceDirectories;
	bool mPreferCurrentAssetDirectory = true;
	swPartDataReference mPartData;

	bool mIsPreview;
	bool mExploded = false;
	std::vector<swVector3> mExplodeLines;
	quint64 mExplodeRevision = 0;
	bool mActive;
	swStep mCurrentStep;
	swVector3 mMouseToolDistance;
	swVector3 mMouseToolMoveStartPosition;
	swVector3 mMouseToolMoveEndPosition;
	bool mMouseToolMovePositionValid = false;
	bool mMouseToolMoveUsesFocus = false;
	bool mMouseToolFirstMove;
	bool mMouseToolSeated = false;
	std::vector<swPreviewInsertPartInformation> mPreviewInsertPartInfo;

	std::vector<std::unique_ptr<swPart>> mParts;
	std::vector<std::unique_ptr<swCamera>> mCameras;
	std::vector<std::unique_ptr<swLight>> mLights;
	std::vector<std::unique_ptr<swGroup>> mGroups;
	QStringList mFileLines;
	QStringList mInstructionLines;
	std::vector<swPose> mPoses;
	bool mHasDirectGeometry = false;

	std::vector<std::unique_ptr<swModelHistory>> mHistorySequence;
	std::vector<std::pair<swModel*, std::unique_ptr<swModelHistoryEdit>>> mJointsEdits;
	bool mJointPick = false;
	const swPart* mJointRotate = nullptr;
	const swPart* mJointFocus = nullptr;
	bool mJointOverview = false;
	const swPart* mJointOverviewPart = nullptr;
	std::map<const swPart*, size_t> mJointMemory;
	std::vector<const swPart*> mJointHover;
	std::vector<swPart*> mJointSetPath;
	swPart* mJointsJoint = nullptr;
	size_t mJointsJointIndex = 0;
	size_t mJointIndex = 0;
	const swPart* mJointIndexPart = nullptr;
	swVector3 mJointsStartRotation;
	swMatrix33 mJointsWorldRotation;
	swVector3 mJointsRight;
	swVector3 mJointsUp;
	swObjectPropertyId mActivePropertyEdit = swObjectPropertyId::Count;
	quint64 mSavedHistoryRevision = 0;
	quint64 mNextHistoryRevision = 1;
	std::vector<std::unique_ptr<swModelHistoryEntry>> mUndoHistory;
	std::vector<std::unique_ptr<swModelHistoryEntry>> mRedoHistory;

	Q_DECLARE_TR_FUNCTIONS(swModel);
};
