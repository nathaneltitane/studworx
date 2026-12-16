#include "sw_global.h"
#include "sw_view.h"
#include "sw_view_widget.h"
#include <stdlib.h>
#include "sw_window_main.h"
#include "sw_object_light.h"
#include "sw_object_camera.h"
#include "sw_texture_font.h"
#include "sw_texture.h"
#include "sw_object_part.h"
#include "sw_data_part.h"
#include "sw_track_train.h"
#include "sw_scene.h"
#include "sw_context.h"
#include "sw_view_manipulator.h"
#include "sw_view_cube.h"
#include "sw_widget_find_replace.h"
#include "sw_library.h"
#include "sw_window_utilities.h"

void swView::OnDraw()
{
	if (!mModel)
		return;

//#define SW_PROFILE_DRAW
#ifdef SW_PROFILE_DRAW
	static std::array<GLuint64, 30> QueryResults;
	static std::array<qint64, 30> TimerResults;
	static int FrameNumber;

	QElapsedTimer Timer;
	QOpenGLTimerQuery Query;

	if (!Query.isCreated())
		Query.create();

	Query.begin();
	Timer.start();
#endif

	const swPreferences& Preferences = swGetPreferences();

	// the turntable shows the bare model
	const bool DrawOverlays = mWidget != nullptr && mViewType != swViewType::Turntable;
	const bool DrawInterface = mWidget != nullptr && mViewType == swViewType::View;

	swRenderTarget RenderTarget = swRenderTarget::ModelView;

	if (mViewType == swViewType::PartsList)
		RenderTarget = swRenderTarget::Parts;
	else if (mViewType == swViewType::Preview)
		RenderTarget = swRenderTarget::Preview;
	else if (mViewType == swViewType::MinifigureBuilder)
		RenderTarget = swRenderTarget::MinifigureBuilder;

	const swRenderSettings RenderSettings = Preferences.GetRenderSettings(RenderTarget);
	swShadingMode ShadingMode = RenderSettings.ShadingMode;
	if (ShadingMode == swShadingMode::Wireframe && !mWidget)
		ShadingMode = swShadingMode::Flat;

	mScene->SetShadingMode(ShadingMode);
	mScene->SetLightingStyle(Preferences.mLightingStyle);
	mScene->SetLineSettings(RenderSettings.DrawEdgeLines, RenderSettings.DrawConditionalLines, RenderSettings.LineWidth * mLineWidthScale);
	mScene->SetAllowLOD(Preferences.mAllowLOD && mWidget != nullptr);
	mScene->SetRequireCompleteAssets(static_cast<bool>(mRenderFramebuffer));
	mScene->SetRequireGeneratedMeshes(mRenderFramebuffer && mViewType != swViewType::PartsList);
	mScene->SetLODDistance(Preferences.mMeshLODDistance);
	mScene->SetCutaway(mViewType == swViewType::View ? mCutawayShape : swCutawayShape::None, GetCutawayMatrix(), Preferences.mCutawayEdges);

	mScene->Begin(mCamera->mWorldView);

	if (mOverrideFadeSteps)
		mScene->SetFadeColor(mFadeStepsColor);

	if (mOverrideHighlightNewParts)
		mScene->SetHighlightColor(mHighlightNewPartsColor);

	// the joints tool outlines in red
	swModel* JointsModel = GetActiveModel();
	const bool DrawJoint = DrawInterface && mViewType == swViewType::View && JointsModel && gMainWindow && (gMainWindow->GetTool() == swTool::Joints || gMainWindow->IsJointsPanelVisible() || JointsModel->IsJointFocused());

	// new parts keep their highlight until a joint shows
	const bool DrawJointHighlight = DrawJoint && (JointsModel->IsJointPick() || JointsModel->IsJointOverview() || JointsModel->GetJointPart());

	// a locked joint shows deactivated

	if (DrawJointHighlight)
		mScene->SetHighlightColor(!JointsModel->IsJointPick() && !JointsModel->IsJointOverview() && JointsModel->IsJointLocked() ? swGetPreferences().mObjectDeactivatedColor : swClampStepColorAlpha(SW_RGBA(255, 0, 0, 255)));

	mScene->SetActiveSubmodelInstance(mActiveSubmodelInstance, mActiveSubmodelTransform, GetModelEditingPath());

	// fade all but the jointed submodel
	if (DrawInterface && mViewType == swViewType::View && JointsModel && gMainWindow && Preferences.mFadeJoint)
	{
		const swTool Tool = gMainWindow->GetTool();

		// dragging with the joints tool turns the joint
		if (Tool == swTool::Joints && (JointsModel->IsJointPick() || Preferences.mFadeJointMoving))
			mScene->SetJointFadePart(JointsModel->GetJointPart());
		else if (JointsModel->IsJointFocused() && !JointsModel->IsJointOverview() && (Preferences.mFadeJointMoving || (Tool != swTool::Move && Tool != swTool::Rotate)))
			mScene->SetJointFadePart(JointsModel->GetJointPart());
	}

	// picking shows only the hovered part

	mScene->SetDrawInterface(DrawInterface && !(DrawJoint && JointsModel->IsJointPick()));

	bool DrawInsertPreview = DrawInterface && std::any_of(mViews.begin(), mViews.end(), [](swView* View){ return View->mTrackTool == swTrackTool::Insert || View->mTrackTool == swTrackTool::VectorConnection; });
	mScene->SetDrawInsertPreview(DrawInsertPreview);
	
	// step effects belong to the main view

	const bool HighlightNewParts = mOverrideHighlightNewParts ? mHighlightNewParts : Preferences.mHighlightNewParts && mViewType == swViewType::View;
	const bool FadeSteps = (mOverrideFadeSteps ? mFadeSteps : Preferences.mFadeSteps) && mViewType == swViewType::View;

	mModel->GetScene(mScene.get(), mCamera, !DrawJointHighlight && HighlightNewParts, FadeSteps);

	if (DrawJoint)
		JointsModel->AddJointHighlight(mScene.get(), JointsModel != mModel ? mActiveSubmodelTransform : swMatrix44Identity());

	if (DrawJoint && mJointRingHover >= 0)
		if (const std::vector<swJointRing> Rings = JointsModel->GetJointRings(); mJointRingHover < static_cast<int>(Rings.size()))
			JointsModel->AddJointRingHighlight(mScene.get(), JointsModel != mModel ? mActiveSubmodelTransform : swMatrix44Identity(), Rings[mJointRingHover]);

	if (DrawInterface && mViewType == swViewType::View && JointsModel && Preferences.mHoverOutline && mTrackButton == swTrackButton::None)
		JointsModel->AddHoverOutline(mScene.get(), JointsModel != mModel ? mActiveSubmodelTransform : swMatrix44Identity(), mHoverChain);

	// the vector connection outlines the picked and hovered parts
	if (DrawInterface && mViewType == swViewType::View && JointsModel && mTrackTool == swTrackTool::VectorConnection)
	{
		std::vector<const swPart*> Parts;

		for (const std::optional<swVectorConnectionPick>* Pick : { &mVectorSource, &mVectorTarget, &mVectorHover })
			if (*Pick)
				Parts.push_back((*Pick)->Part);

		JointsModel->AddPartsHoverOutline(mScene.get(), JointsModel != mModel ? mActiveSubmodelTransform : swMatrix44Identity(), Parts);
	}

	mScene->End();

	int TotalTileRows = 1;
	int TotalTileColumns = 1;

	// tiles overlap so outlines see past their edges

	const int TilePadding = 16;
	int TileStepWidth = mWidth;
	int TileStepHeight = mHeight;
	const bool Tiled = !mRenderImage.isNull() && (mRenderImage.width() > mWidth || mRenderImage.height() > mHeight) && mWidth > 4 * TilePadding && mHeight > 4 * TilePadding;

	if (Tiled)
	{
		TileStepWidth = mWidth - 2 * TilePadding;
		TileStepHeight = mHeight - 2 * TilePadding;
		TotalTileColumns = (mRenderImage.width() + TileStepWidth - 1) / TileStepWidth;
		TotalTileRows = (mRenderImage.height() + TileStepHeight - 1) / TileStepHeight;
	}

	for (int CurrentTileRow = 0; CurrentTileRow < TotalTileRows; CurrentTileRow++)
	{
		for (int CurrentTileColumn = 0; CurrentTileColumn < TotalTileColumns; CurrentTileColumn++)
		{
			mContext->SetDefaultState();
			mContext->SetViewport(0, 0, mWidth, mHeight);

			DrawBackground();

			const swMatrix44 ProjectionMatrix = Tiled ? GetTileProjectionMatrix(CurrentTileColumn * TileStepWidth - TilePadding, CurrentTileRow * TileStepHeight - TilePadding, mWidth, mHeight) : GetProjectionMatrix();

			mContext->SetProjectionMatrix(ProjectionMatrix);

			mContext->SetLineWidth(RenderSettings.LineWidth * mLineWidthScale);

			// outline the new parts
			const bool OutlineImage = mViewType == swViewType::View && mRenderFramebuffer && !mRenderImage.isNull() && mScene->HasHighlightedMeshes();
			const bool SelectionOutline = Preferences.mHighlightRenderMode == swHighlightRenderMode::Outline && (mScene->HasSelectedMeshes() || mScene->HasHighlightedMeshes());
			const bool OutlineEnabled = ((DrawInterface && !mRenderFramebuffer && mRenderImage.isNull()) || OutlineImage) &&
				ShadingMode != swShadingMode::Wireframe && (SelectionOutline || mScene->HasHoverMeshes()) && PrepareOutlineFramebuffers();
			
			bool OutlineMasksReady = false;

			mScene->SetHighlightRenderMode(OutlineEnabled && Preferences.mHighlightRenderMode == swHighlightRenderMode::Outline ? swHighlightRenderMode::Outline : swHighlightRenderMode::Tint);
			mScene->Draw(mContext, [this, OutlineEnabled, DrawInterface, &OutlineMasksReady]()
			{
				if (OutlineEnabled)
					OutlineMasksReady = GenerateOutlineMasks();

				if (DrawInterface)
					DrawGrid();
			});

			if (OutlineEnabled && OutlineMasksReady)
				mContext->DrawOutline(*mOutlineFullFramebuffer, *mOutlineVisibleFramebuffer, mWidget ? mWidget->GetDeviceScale() : mLineWidthScale, mOverrideHighlightNewParts ? mHighlightNewPartsWidth : swGetPreferences().mSelectionOutlineWidth, mScene->GetHighlightColor(), mScene->GetHoverColor(), mScene->GetMissingColor());

			if (OutlineEnabled && !OutlineMasksReady)
			{
				mScene->SetHighlightRenderMode(swHighlightRenderMode::Tint);
				
				DrawBackground();
				
				mContext->SetProjectionMatrix(ProjectionMatrix);
				
				mScene->Draw(mContext, [this]() { DrawGrid(); });
			}

			if (!mRenderImage.isNull())
			{
				UnbindRenderFramebuffer();
				QImage TileImage = GetRenderFramebufferImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
				BindRenderFramebuffer();

				if (TileImage.isNull())
				{
					mRenderImage = QImage();
					return;
				}

				const quint8* Buffer = TileImage.constBits();
				uchar* ImageBuffer = mRenderImage.bits();

				if (!ImageBuffer)
				{
					mRenderImage = QImage();
					return;
				}

				// copy the tile without its padding

				const int Padding = Tiled ? TilePadding : 0;
				const int CopyWidth = qMin(TileStepWidth, mRenderImage.width() - CurrentTileColumn * TileStepWidth);
				const int CopyHeight = qMin(TileStepHeight, mRenderImage.height() - CurrentTileRow * TileStepHeight);
				const int SourceTop = mHeight - Padding - CopyHeight;
				const int TargetTop = mRenderImage.height() - CurrentTileRow * TileStepHeight - CopyHeight;
				const int TargetLeft = CurrentTileColumn * TileStepWidth;

				for (int y = 0; y < CopyHeight; y++)
				{
					const quint8* Source = Buffer + (SourceTop + y) * TileImage.bytesPerLine() + Padding * 4;
					uchar* Target = ImageBuffer + (TargetTop + y) * mRenderImage.bytesPerLine() + TargetLeft * 4;

					memcpy(Target, Source, CopyWidth * 4);
				}
			}
		}
	}

	if (DrawInterface)
		mScene->DrawInterfaceObjects(mContext);

	if (DrawInterface)
		DrawCutaway();

	if (DrawInterface)
	{
		DrawExplodeLines();
		DrawConnectionMarkers();
		DrawVectorConnection();
		DrawJointRings();
	}

	if (DrawOverlays)
		DrawAxes();

	if (DrawInterface && mTrackTool != swTrackTool::Insert && !GetActiveModel()->IsJointOverview())
	{
		swTool Tool = gMainWindow->GetTool();
		swModel* ActiveModel = GetActiveModel();

		if ((Tool == swTool::Select || Tool == swTool::Move) && mTrackButton == swTrackButton::None && ActiveModel->AnyObjectsSelected())
			mViewManipulator->DrawSelectMove(mTrackButton, mTrackTool, mTrackToolSection);
		else if (GetCurrentTool() == swTool::Move && mTrackButton != swTrackButton::None)
			mViewManipulator->DrawSelectMove(mTrackButton, mTrackTool, mTrackToolSection);
		else if ((Tool == swTool::Rotate || (Tool == swTool::Select && mTrackButton != swTrackButton::None && mTrackTool >= swTrackTool::RotateX && mTrackTool <= swTrackTool::RotateCamera)) && ActiveModel->CanRotateSelection())
			mViewManipulator->DrawRotate(mTrackButton, mTrackTool);
		else if ((mTrackTool == swTrackTool::Select || mTrackTool == swTrackTool::ZoomRegion) && mTrackButton != swTrackButton::None)
			DrawSelectZoomRegionOverlay();
		else if (Tool == swTool::RotateView && mTrackButton == swTrackButton::None)
			DrawRotateViewOverlay();
	}

	if (DrawOverlays)
	{
		mViewCube->Draw();

		DrawViewport();
	}

#ifdef SW_PROFILE_DRAW
	qint64 TimerElapsed = Timer.nsecsElapsed();
	Query.end();

	GLuint64 QueryElapsed = Query.waitForResult();
	QueryResults[FrameNumber % QueryResults.size()] = QueryElapsed;
	TimerResults[FrameNumber % TimerResults.size()] = TimerElapsed;
	FrameNumber++;

	GLuint64 QueryAverage = 0;
	for (GLuint64 Result : QueryResults)
		QueryAverage += Result;
	QueryAverage /= QueryResults.size();

	GLuint64 TimerAverage = 0;
	for (GLuint64 Result : TimerResults)
		TimerAverage += Result;
	TimerAverage /= TimerResults.size();

	if (gTexFont.IsLoaded())
	{
		mContext->SetWorldMatrix(swMatrix44Identity());
		mContext->SetViewMatrix(swMatrix44Translation(swVector3(0.375, 0.375, 0.0)));
		mContext->SetProjectionMatrix(swMatrix44Orthographic(0.0f, mWidth, 0.0f, mHeight, -1.0f, 1.0f));

		QString Line = QString("GPU: %1 CPU: %2").arg(QString::number(QueryAverage / 1000000.0, 'f', 2), QString::number(TimerAverage / 1000000.0, 'f', 2));

		mContext->SetMaterial(swMaterialType::TextSDF);
		mContext->SetColor(swVector4FromColor(swGetPreferences().mTextColor));
		mContext->SetTextHaloColor(swVector4FromColor(swGetPreferences().mTextHaloColor));
		mContext->BindTexture2D(gTexFont.GetTexture());

		mContext->EnableDepthTest(false);
		mContext->EnableColorBlend(true);

		gTexFont.PrintText(mContext, 3.0f, (float)mHeight - 1.0f - 6.0f, 0.0f, Line.toLatin1().constData());

		mContext->EnableColorBlend(false);
		mContext->EnableDepthTest(true);
	}

	Redraw();
#endif

	// status bar follows the focused view
	if (gMainWindow && mLastFocusedView == this && !mContext->IsOffscreen())
		gMainWindow->UpdateViewOrientation(mCamera);

	mContext->ClearResources();
}

bool swView::HasMissingAssets() const
{
	return mScene->HasMissingAssets();
}

void swView::DrawBackground() const
{
	swBackgroundMode BackgroundMode = mBackgroundMode;

	if (BackgroundMode == swBackgroundMode::Default)
		BackgroundMode = mContext->IsOffscreen() ? swBackgroundMode::Transparent : swBackgroundMode::Opaque;

	switch (BackgroundMode)
	{
	case swBackgroundMode::CustomColor:
	{
		swVector4 BackgroundColor(swVector4FromColor(mBackgroundColor));
		BackgroundColor.x *= BackgroundColor.w;
		BackgroundColor.y *= BackgroundColor.w;
		BackgroundColor.z *= BackgroundColor.w;
		mContext->ClearColorAndDepth(BackgroundColor);
		return;
	}

	// framebuffer pixels are premultiplied
	case swBackgroundMode::Transparent:
		mContext->ClearColorAndDepth(swVector4(0.0f, 0.0f, 0.0f, 0.0f));
		return;

	case swBackgroundMode::Default:
	case swBackgroundMode::Opaque:
		break;
	}

	const swPreferences& Preferences = swGetPreferences();

	swVector4 BackgroundColor(swVector3FromColor(Preferences.mBackgroundSolidColor), 1.0f);
	mContext->ClearColorAndDepth(BackgroundColor);
}

void swView::DrawViewport() const
{
	float Scale = GetUIScale();
	float Width = mWidth / Scale;
	float Height = mHeight / Scale;

	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(swMatrix44Translation(swVector3(0.375, 0.375, 0.0)));
	mContext->SetProjectionMatrix(swMatrix44Orthographic(0.0f, Width, 0.0f, Height, -1.0f, 1.0f));
	mContext->SetLineWidth(1.0f);

	mContext->SetDepthWrite(false);
	mContext->EnableDepthTest(false);

	mContext->SetMaterial(swMaterialType::UnlitColor);

	if (mLastFocusedView == this)
		mContext->SetColor(swVector4FromColor(swGetPreferences().mActiveViewColor));
	else
		mContext->SetColor(swVector4FromColor(swGetPreferences().mInactiveViewColor));

	float Verts[8] = { 0.0f, 0.0f, Width - 1.0f, 0.0f, Width - 1.0f, Height - 1.0f, 0.0f, Height - 1.0f };

	if (mDrawViewportBorder)
	{
		mContext->SetVertexBufferPointer(Verts);
		mContext->SetVertexFormatPosition(2);
		mContext->DrawPrimitives(GL_LINE_LOOP, 0, 4);
	}

	// show the camera name in model views
	QString CameraName = mViewType == swViewType::View ? QString() : mCamera->GetName();

	if (!CameraName.isEmpty() && gTexFont.IsLoaded())
	{
		mContext->SetMaterial(swMaterialType::TextSDF);
		mContext->SetColor(swVector4FromColor(swGetPreferences().mTextColor));
		mContext->SetTextHaloColor(swVector4FromColor(swGetPreferences().mTextHaloColor));
		mContext->BindTexture2D(gTexFont.GetTexture());

		mContext->EnableColorBlend(true);

		// todo unicode camera names
		gTexFont.PrintText(mContext, 3.0f, (float)Height - 1.0f - 6.0f, 0.0f, CameraName.toLatin1().constData());

		mContext->EnableColorBlend(false);
	}

	mContext->SetDepthWrite(true);
	mContext->EnableDepthTest(true);
}

void swView::DrawAxes() const
{
	const swPreferences& Preferences = swGetPreferences();

	switch (mViewType)
	{
		case swViewType::View:
			if (!Preferences.mDrawAxes || !IsMainView())
				return;
			break;

		case swViewType::Preview:
			if (!Preferences.mDrawPreviewAxis)
				return;
			break;

		case swViewType::MinifigureBuilder:
		case swViewType::PartsList:
		case swViewType::Turntable:
		case swViewType::Count:
			return;
	}

	struct swAxisVertex
	{
		float x, y, z;
		quint32 Color;
	};

	// arrows reach the cube faces
	const float IconSize = static_cast<float>(mViewType == swViewType::Preview ? Preferences.mPreviewAxisIconSize : Preferences.mAxisIconSize);
	const float FaceDistance = IconSize / 2.0f * SW_VIEW_CUBE_HALF_SIZE / SW_VIEW_CUBE_BOUNDARY;
	const float LabelGap = 2.0f + IconSize / 24.0f;
	const float LabelDistance = qMin(FaceDistance + LabelGap, IconSize / 2.0f - 8.0f);
	const float ArrowLength = Preferences.mAxisIconLabels ? qMin(FaceDistance, LabelDistance - LabelGap) : FaceDistance;

	// tips three times the line width
	const float LineWidth = qMax(1.0f, roundf(IconSize / 48.0f));
	const float TipLength = 3.0f * LineWidth;
	const float TipRadius = 0.4f * TipLength;

	// line and capped cone
	constexpr int ConeSegments = 24;
	constexpr int AxisVertexCount = ConeSegments + 3;
	constexpr int ArrowCountMax = 6;
	constexpr int ConeIndexCount = ConeSegments * 6;
	const int ArrowCount = Preferences.mAxisIconNegative ? ArrowCountMax : 3;
	const int LineIndexCount = ArrowCount * 2;
	const quint32 Colors[ArrowCountMax] = { Preferences.mAxisXColor, Preferences.mAxisYColor, Preferences.mAxisZColor, Preferences.mAxisXNegativeColor, Preferences.mAxisYNegativeColor, Preferences.mAxisZNegativeColor };

	swAxisVertex Verts[AxisVertexCount * ArrowCountMax];
	GLushort Indices[(2 + ConeIndexCount) * ArrowCountMax];
	GLushort* ConeIndex = Indices + LineIndexCount;

	for (int Arrow = 0; Arrow < ArrowCount; Arrow++)
	{
		swAxisVertex* AxisVerts = Verts + Arrow * AxisVertexCount;
		const GLushort Base = static_cast<GLushort>(Arrow * AxisVertexCount);
		const int Axis = Arrow % 3;
		const float Sign = Arrow < 3 ? 1.0f : -1.0f;
		const int Side1 = (Axis + 1) % 3, Side2 = (Axis + 2) % 3;
		float Point[3] = { 0.0f, 0.0f, 0.0f };

		auto SetVertex = [&](int Index)
		{
			AxisVerts[Index] = { Point[0], Point[1], Point[2], Colors[Arrow] };
		};

		SetVertex(0);
		Point[Axis] = Sign * ArrowLength;
		SetVertex(1);
		Point[Axis] = Sign * (ArrowLength - TipLength);
		SetVertex(2);

		for (int Segment = 0; Segment < ConeSegments; Segment++)
		{
			const float Angle = Segment * 2.0f * SW_PI / ConeSegments;
			Point[Side1] = TipRadius * cosf(Angle);
			Point[Side2] = TipRadius * sinf(Angle);
			SetVertex(3 + Segment);

			const GLushort Ring = Base + 3 + Segment;
			const GLushort NextRing = Base + 3 + (Segment + 1) % ConeSegments;
			*ConeIndex++ = Base + 1; *ConeIndex++ = Ring; *ConeIndex++ = NextRing;
			*ConeIndex++ = Base + 2; *ConeIndex++ = NextRing; *ConeIndex++ = Ring;
		}

		Indices[Arrow * 2] = Base;

		// stop the line at the cone base
		Indices[Arrow * 2 + 1] = Base + 2;
	}

	// box in the view corner
	const float Offset = roundf(IconSize / 2.0f);
	const float Scale = GetUIScale();
	const float Width = mWidth / Scale;
	const float Height = mHeight / Scale;
	const bool Left = Preferences.mAxisIconLocation == swAxisIconLocation::BottomLeft || Preferences.mAxisIconLocation == swAxisIconLocation::TopLeft;
	const bool Bottom = Preferences.mAxisIconLocation == swAxisIconLocation::BottomLeft || Preferences.mAxisIconLocation == swAxisIconLocation::BottomRight;
	const swMatrix44 TranslationMatrix = swMatrix44Translation(swVector3(Left ? Offset : Width - Offset, Bottom ? Offset : Height - Offset, 0.0f));

	swMatrix44 WorldViewMatrix = mCamera->mWorldView;
	WorldViewMatrix.SetTranslation(swVector3(0, 0, 0));

	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(swMultiply(WorldViewMatrix, TranslationMatrix));
	mContext->SetProjectionMatrix(swMatrix44Orthographic(0, Width, 0, Height, -IconSize, IconSize));

	// same box as the cube
	if (Preferences.mAxisIconCubeOutline)
	{
		// meet the cube border
		const float Outer = FaceDistance * (1.005f + 2.0f / (IconSize * Scale)) - 0.5f / Scale;

		// one vertex per axis
		const float Inner = Outer * (SW_VIEW_CUBE_HALF_SIZE - SW_VIEW_CUBE_CHAMFER) / SW_VIEW_CUBE_HALF_SIZE;
		float BoxVerts[8 * 3 * 3];
		GLushort BoxIndices[48 * 2];
		GLushort* BoxIndex = BoxIndices;

		for (int Corner = 0; Corner < 8; Corner++)
		{
			for (int Axis = 0; Axis < 3; Axis++)
			{
				for (int Coordinate = 0; Coordinate < 3; Coordinate++)
				{
					const float Sign = (Corner & (1 << Coordinate)) ? 1.0f : -1.0f;
					BoxVerts[(Corner * 3 + Axis) * 3 + Coordinate] = Sign * (Coordinate == Axis ? Outer : Inner);
				}

				// edges toward the neighbor corners
				*BoxIndex++ = static_cast<GLushort>(Corner * 3 + Axis);
				*BoxIndex++ = static_cast<GLushort>(Corner * 3 + (Axis + 1) % 3);

				for (int Neighbor = 0; Neighbor < 3; Neighbor++)
				{
					const int NeighborCorner = Corner ^ (1 << Neighbor);

					if (Neighbor != Axis && Corner < NeighborCorner)
					{
						*BoxIndex++ = static_cast<GLushort>(Corner * 3 + Axis);
						*BoxIndex++ = static_cast<GLushort>(NeighborCorner * 3 + Axis);
					}
				}
			}
		}

		// alpha keeps the overlay range
		swVector4 OutlineColor = swVector4FromColor(Preferences.mAxisIconCubeOutlineColor);
		OutlineColor.w = swOverlayAlpha((SW_RGBA_ALPHA(Preferences.mAxisIconCubeOutlineColor) * 100 + 127) / 255);

		mContext->SetMaterial(swMaterialType::UnlitColor);
		mContext->SetColor(OutlineColor);
		mContext->EnableColorBlend(true);
		mContext->SetLineWidth(Scale);
		mContext->SetVertexBufferPointer(BoxVerts);
		mContext->SetVertexFormatPosition(3);
		mContext->SetIndexBufferPointer(BoxIndices);

		// keep the outline behind the axis
		mContext->SetDepthWrite(false);
		mContext->DrawIndexedPrimitives(GL_LINES, static_cast<GLsizei>(BoxIndex - BoxIndices), GL_UNSIGNED_SHORT, 0);
		mContext->SetDepthWrite(true);
		mContext->EnableColorBlend(false);
	}

	mContext->SetLineWidth(LineWidth * Scale);
	mContext->SetMaterial(swMaterialType::UnlitVertexColor);
	mContext->SetVertexBufferPointer(Verts);
	mContext->SetVertexFormat(0, 3, 0, 0, 4, false);
	mContext->SetIndexBufferPointer(Indices);

	mContext->DrawIndexedPrimitives(GL_LINES, LineIndexCount, GL_UNSIGNED_SHORT, 0);
	mContext->SetLineWidth(1.0f);
	mContext->DrawIndexedPrimitives(GL_TRIANGLES, ConeIndexCount * ArrowCount, GL_UNSIGNED_SHORT, LineIndexCount * 2);

	if (!Preferences.mAxisIconLabels || !gTexFont.IsLoaded())
		return;

	mContext->SetMaterial(swMaterialType::TextSDF);
	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(TranslationMatrix);
	mContext->BindTexture2D(gTexFont.GetTexture());
	mContext->EnableColorBlend(true);

	float TextBuffer[6 * 5 * 3];
	swVector3 PosX = swMultiply30(swVector3(LabelDistance, 0.0f, 0.0f), WorldViewMatrix);
	gTexFont.GetGlyphTriangles(PosX.x, PosX.y, PosX.z, 'X', TextBuffer);
	swVector3 PosY = swMultiply30(swVector3(0.0f, LabelDistance, 0.0f), WorldViewMatrix);
	gTexFont.GetGlyphTriangles(PosY.x, PosY.y, PosY.z, 'Y', TextBuffer + 5 * 6);
	swVector3 PosZ = swMultiply30(swVector3(0.0f, 0.0f, LabelDistance), WorldViewMatrix);
	gTexFont.GetGlyphTriangles(PosZ.x, PosZ.y, PosZ.z, 'Z', TextBuffer + 5 * 6 * 2);

	mContext->SetVertexBufferPointer(TextBuffer);
	mContext->SetVertexFormat(0, 3, 0, 2, 0, false);

	// labels need no halo
	mContext->SetColor(swVector4FromColor(swGetPreferences().mTextColor));
	mContext->SetTextHaloColor(swVector4(0.0f, 0.0f, 0.0f, 0.0f));
	mContext->DrawPrimitives(GL_TRIANGLES, 0, 6 * 3);

	mContext->EnableColorBlend(false);
}

// use to fill the cutaway shape triangles
static void swAddCutawayShapeTriangles(swCutawayShape CutawayShape, std::vector<float>& Verts)
{
	const int Segments = 32;
	const int Rings = 16;

	const auto AddVertex = [&Verts](const swVector3& Point)
	{
		Verts.push_back(Point.x);
		Verts.push_back(Point.y);
		Verts.push_back(Point.z);
	};

	const auto AddQuad = [&AddVertex](const swVector3& Point1, const swVector3& Point2, const swVector3& Point3, const swVector3& Point4)
	{
		AddVertex(Point1);
		AddVertex(Point2);
		AddVertex(Point3);
		AddVertex(Point1);
		AddVertex(Point3);
		AddVertex(Point4);
	};

	if (CutawayShape == swCutawayShape::Cube)
	{
		const swVector3 Axes[3] = { swVector3(1.0f, 0.0f, 0.0f), swVector3(0.0f, 1.0f, 0.0f), swVector3(0.0f, 0.0f, 1.0f) };

		for (int AxisIndex = 0; AxisIndex < 3; AxisIndex++)
		{
			const swVector3& Side = Axes[(AxisIndex + 1) % 3];
			const swVector3& Up = Axes[(AxisIndex + 2) % 3];

			for (float Face = -1.0f; Face <= 1.0f; Face += 2.0f)
			{
				const swVector3 Normal = Axes[AxisIndex] * Face;

				AddQuad(Normal - Side - Up, Normal + Side - Up, Normal + Side + Up, Normal - Side + Up);
			}
		}
	}
	else if (CutawayShape == swCutawayShape::Sphere)
	{
		const auto SpherePoint = [](int Ring, int Segment)
		{
			const float Latitude = Ring * SW_PI / Rings - SW_PI / 2.0f;
			const float Longitude = Segment * 2.0f * SW_PI / Segments;

			return swVector3(cosf(Latitude) * cosf(Longitude), cosf(Latitude) * sinf(Longitude), sinf(Latitude));
		};

		for (int Ring = 0; Ring < Rings; Ring++)
			for (int Segment = 0; Segment < Segments; Segment++)
				AddQuad(SpherePoint(Ring, Segment), SpherePoint(Ring, Segment + 1), SpherePoint(Ring + 1, Segment + 1), SpherePoint(Ring + 1, Segment));
	}
	else if (CutawayShape == swCutawayShape::Cylinder)
	{
		const swVector3 Height(0.0f, 0.0f, 1.0f);

		for (int Segment = 0; Segment < Segments; Segment++)
		{
			const float Angle1 = Segment * 2.0f * SW_PI / Segments;
			const float Angle2 = (Segment + 1) * 2.0f * SW_PI / Segments;
			const swVector3 Side1(cosf(Angle1), sinf(Angle1), 0.0f);
			const swVector3 Side2(cosf(Angle2), sinf(Angle2), 0.0f);

			AddQuad(Side1 - Height, Side2 - Height, Side2 + Height, Side1 + Height);
			AddVertex(Height);
			AddVertex(Side1 + Height);
			AddVertex(Side2 + Height);
			AddVertex(-Height);
			AddVertex(Side2 - Height);
			AddVertex(Side1 - Height);
		}
	}
}

void swView::DrawCutaway() const
{
	if (mViewType != swViewType::View || mCutawayShape == swCutawayShape::None)
		return;

	const int CircleSegments = 48;
	float Verts[CircleSegments * 3 * 2 * 3];
	int VertexCount = 0;

	const auto AddVertex = [&Verts, &VertexCount](float x, float y, float z)
	{
		Verts[VertexCount * 3] = x;
		Verts[VertexCount * 3 + 1] = y;
		Verts[VertexCount * 3 + 2] = z;
		VertexCount++;
	};

	if (mCutawayShape == swCutawayShape::Cube)
	{
		for (int AxisIndex = 0; AxisIndex < 3; AxisIndex++)
		{
			for (int Corner = 0; Corner < 4; Corner++)
			{
				float Start[3], End[3];

				Start[AxisIndex] = -1.0f;
				End[AxisIndex] = 1.0f;
				Start[(AxisIndex + 1) % 3] = End[(AxisIndex + 1) % 3] = Corner & 1 ? 1.0f : -1.0f;
				Start[(AxisIndex + 2) % 3] = End[(AxisIndex + 2) % 3] = Corner & 2 ? 1.0f : -1.0f;

				AddVertex(Start[0], Start[1], Start[2]);
				AddVertex(End[0], End[1], End[2]);
			}
		}
	}
	else if (mCutawayShape == swCutawayShape::Cylinder)
	{
		for (int Segment = 0; Segment < CircleSegments; Segment++)
		{
			const float Angle1 = Segment * 2.0f * SW_PI / CircleSegments;
			const float Angle2 = (Segment + 1) * 2.0f * SW_PI / CircleSegments;

			for (float Height = -1.0f; Height <= 1.0f; Height += 2.0f)
			{
				AddVertex(cosf(Angle1), sinf(Angle1), Height);
				AddVertex(cosf(Angle2), sinf(Angle2), Height);
			}

			// side lines join the circles
			if (Segment % (CircleSegments / 4) == 0)
			{
				AddVertex(cosf(Angle1), sinf(Angle1), -1.0f);
				AddVertex(cosf(Angle1), sinf(Angle1), 1.0f);
			}
		}
	}
	else
	{
		for (int AxisIndex = 0; AxisIndex < 3; AxisIndex++)
		{
			for (int Segment = 0; Segment < CircleSegments; Segment++)
			{
				for (int Step = 0; Step < 2; Step++)
				{
					const float Angle = (Segment + Step) * 2.0f * SW_PI / CircleSegments;
					float Point[3];

					Point[AxisIndex] = 0.0f;
					Point[(AxisIndex + 1) % 3] = cosf(Angle);
					Point[(AxisIndex + 2) % 3] = sinf(Angle);

					AddVertex(Point[0], Point[1], Point[2]);
				}
			}
		}
	}

	const swMatrix44 WorldMatrix(swVector4(mCutawayShapeAxes[0] * mCutawaySize, 0.0f), swVector4(mCutawayShapeAxes[1] * mCutawaySize, 0.0f), swVector4(mCutawayShapeAxes[2] * mCutawaySize, 0.0f), swVector4(mCutawayCenter, 1.0f));

	mContext->SetLineWidth(1.0f);
	mContext->SetMaterial(swMaterialType::UnlitColor);
	mContext->SetWorldMatrix(WorldMatrix);
	mContext->SetViewMatrix(mCamera->mWorldView);
	mContext->SetProjectionMatrix(GetProjectionMatrix());

	// light shade where the cut runs
	std::vector<float> ShadeVerts;
	swAddCutawayShapeTriangles(mCutawayShape, ShadeVerts);

	mContext->EnableColorBlend(true);
	mContext->SetDepthWrite(false);
	swVector4 ShadeColor = swVector4FromColor(swGetPreferences().mCutawayShadeColor);
	ShadeColor.w = swOverlayAlpha((SW_RGBA_ALPHA(swGetPreferences().mCutawayShadeColor) * 100 + 127) / 255);
	mContext->SetColor(ShadeColor);
	mContext->SetVertexBufferPointer(ShadeVerts.data());
	mContext->SetVertexFormatPosition(3);
	mContext->DrawPrimitives(GL_TRIANGLES, 0, static_cast<int>(ShadeVerts.size() / 3));
	mContext->SetDepthWrite(true);
	mContext->EnableColorBlend(false);

	mContext->EnableDepthTest(false);
	mContext->SetColor(swVector4FromColor(swGetPreferences().mOverlayColor));

	mContext->SetVertexBufferPointer(Verts);
	mContext->SetVertexFormatPosition(3);
	mContext->DrawPrimitives(GL_LINES, 0, VertexCount);

	if (mWidget && mCutawayPickShape == swCutawayShape::None)
	{
		// small solid center handle
		const swPreferences& Preferences = swGetPreferences();
		const float CenterSize = GetCutawayHandleLength() * 0.1f;
		const int ActiveHandle = mCutawayDragHandle != -1 ? mCutawayDragHandle : mCutawayHoverHandle;

		mContext->SetWorldMatrix(swMatrix44(swVector4(mCutawayShapeAxes[0] * CenterSize, 0.0f), swVector4(mCutawayShapeAxes[1] * CenterSize, 0.0f), swVector4(mCutawayShapeAxes[2] * CenterSize, 0.0f), swVector4(mCutawayCenter, 1.0f)));
		mContext->SetColor(swVector4FromColor(ActiveHandle == 3 ? Preferences.mObjectFocusedColor : Preferences.mOverlayColor));
		mContext->SetVertexBufferPointer(ShadeVerts.data());
		mContext->SetVertexFormatPosition(3);
		mContext->DrawPrimitives(GL_TRIANGLES, 0, static_cast<int>(ShadeVerts.size() / 3));

		DrawCutawayGizmo();
	}

	mContext->EnableDepthTest(true);
}

// use to draw the cutaway gizmo
// use to join exploded parts back to where they connect
void swView::DrawExplodeLines() const
{
	const swModel* ActiveModel = GetActiveModel();

	if (!ActiveModel || ActiveModel->GetExplodeLines().empty())
		return;

	const std::vector<swVector3>& Lines = ActiveModel->GetExplodeLines();

	mContext->SetLineWidth(swGetPreferences().mLineWidth);
	mContext->SetMaterial(swMaterialType::UnlitColor);
	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(mCamera->mWorldView);
	mContext->SetProjectionMatrix(GetProjectionMatrix());
	mContext->EnableColorBlend(true);
	mContext->SetColor(swVector4FromColor(swGetPreferences().mExplodeLineColor));
	mContext->SetVertexBufferPointer(Lines.data());
	mContext->SetVertexFormatPosition(3);
	mContext->DrawPrimitives(GL_LINES, 0, static_cast<GLsizei>(Lines.size()));
	mContext->EnableColorBlend(false);
}

// use to show the joints to pick as rings
// use to draw the vector connection picks and the line between them
void swView::DrawVectorConnection() const
{
	if (mTrackTool != swTrackTool::VectorConnection || (!mVectorSource && !mVectorHover))
		return;

	const auto IsLive = [this](const std::optional<swVectorConnectionPick>& Pick) { return Pick && IsVectorConnectionPartLive(Pick->Part); };

	if ((mVectorSource && !IsLive(mVectorSource)) || (mVectorTarget && !IsLive(mVectorTarget)) || (mVectorHover && !IsLive(mVectorHover)))
		return;

	const swPreferences& Preferences = swGetPreferences();
	const swModel* ActiveModel = GetActiveModel();
	const swMatrix44 ModelWorld = ActiveModel != mModel ? mActiveSubmodelTransform : swMatrix44Identity();
	const swMatrix44 CameraWorld = swMatrix44AffineInverse(mCamera->mWorldView);
	const swVector3 Right = swNormalize(swMultiply30(swVector3(1.0f, 0.0f, 0.0f), CameraWorld));
	const swVector3 Up = swNormalize(swMultiply30(swVector3(0.0f, 1.0f, 0.0f), CameraWorld));
	const swVector4 Color = swVector4FromColor(Preferences.mVectorConnectionColor);

	// dot radius in pixels, dot outline segments, guide length in LDraw units
	const float DotPixels = 5.0f * GetUIScale();
	const int DotSegments = 20;
	const float GuideLength = 40.0f;

	const auto GetPosition = [&ModelWorld](const swVectorConnectionPick& Pick)
	{
		return swMultiply31(Pick.End.Marker.Position, swMultiply(Pick.Part->mModelWorld, ModelWorld));
	};

	const auto GetDirection = [&ModelWorld](const swVectorConnectionPick& Pick)
	{
		return swNormalize(swMultiply30(Pick.End.Marker.Direction, swMultiply(Pick.Part->mModelWorld, ModelWorld)));
	};

	std::vector<swVector3> Triangles, Lines;

	// a filled dot facing the camera
	const auto AddDot = [&](const swVector3& Position)
	{
		swVector3 Screen = ProjectPoint(Position);
		Screen.x += 1.0f;
		const float Radius = swLength(UnprojectPoint(Screen) - Position) * DotPixels;

		for (int Segment = 0; Segment < DotSegments; Segment++)
			Triangles.insert(Triangles.end(), { Position, swDotRimPoint(Position, Right, Up, Radius, Segment, DotSegments), swDotRimPoint(Position, Right, Up, Radius, Segment + 1, DotSegments) });
	};

	const std::optional<swVectorConnectionPick>& Target = mVectorTarget ? mVectorTarget : mVectorHover;

	if (mVectorSource)
	{
		const swVector3 Source = GetPosition(*mVectorSource);
		swVector3 End;

		AddDot(Source);

		// the guide runs out of the picked opening
		Lines.insert(Lines.end(), { Source, Source + GetDirection(*mVectorSource) * GuideLength });

		if (Target)
		{
			End = GetPosition(*Target);
			AddDot(End);
		}
		else
		{
			// the pointer at the depth of the pick
			const swVector3 Screen = ProjectPoint(Source);
			End = UnprojectPoint(swVector3(static_cast<float>(mMouseX), static_cast<float>(mMouseY), Screen.z));
		}

		Lines.insert(Lines.end(), { Source, End });
	}
	else
		AddDot(GetPosition(*mVectorHover));

	mContext->SetLineWidth(Preferences.mLineWidth);
	mContext->SetMaterial(swMaterialType::UnlitColor);
	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(mCamera->mWorldView);
	mContext->SetProjectionMatrix(GetProjectionMatrix());
	mContext->EnableColorBlend(true);
	mContext->SetDepthWrite(false);

	// always on top of the parts

	mContext->EnableDepthTest(false);
	mContext->SetColor(Color);

	if (!Triangles.empty())
	{
		mContext->SetVertexBufferPointer(Triangles.data());
		mContext->SetVertexFormatPosition(3);
		mContext->DrawPrimitives(GL_TRIANGLES, 0, static_cast<GLsizei>(Triangles.size()));
	}

	if (!Lines.empty())
	{
		mContext->SetVertexBufferPointer(Lines.data());
		mContext->SetVertexFormatPosition(3);
		mContext->DrawPrimitives(GL_LINES, 0, static_cast<GLsizei>(Lines.size()));
	}

	mContext->EnableDepthTest(true);
	mContext->SetDepthWrite(true);
	mContext->EnableColorBlend(false);
	mContext->SetLineWidth(Preferences.mLineWidth);
}

void swView::DrawJointRings() const
{
	const std::vector<swJointRing> Rings = GetJointRings();

	if (Rings.empty())
		return;

	const swPreferences& Preferences = swGetPreferences();

	mContext->SetMaterial(swMaterialType::UnlitColor);
	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(mCamera->mWorldView);
	mContext->SetProjectionMatrix(GetProjectionMatrix());
	mContext->EnableColorBlend(true);
	mContext->SetDepthWrite(false);
	mContext->EnableDepthTest(false);

	for (size_t Index = 0; Index < Rings.size(); Index++)
	{
		const std::vector<swVector3> Points = GetJointRingPoints(Rings[Index]);
		std::vector<swVector3> Band;
		swVector4 Color = swVector4FromColor(Rings[Index].Locked ? Preferences.mObjectDeactivatedColor : Preferences.mObjectFocusedColor);

		// faded until hovered
		Color.w *= static_cast<int>(Index) == mJointRingHover ? 1.0f : 0.6f;

		// a band, wide lines are unsupported

		for (size_t Point = 0; Point <= Points.size(); Point++)
		{
			const swVector3 Offset = Points[Point % Points.size()] - Rings[Index].Pivot;
			Band.push_back(Rings[Index].Pivot + Offset * 0.88f);
			Band.push_back(Rings[Index].Pivot + Offset * 1.12f);
		}

		mContext->SetColor(Color);
		mContext->SetVertexBufferPointer(Band.data());
		mContext->SetVertexFormatPosition(3);
		mContext->DrawPrimitives(GL_TRIANGLE_STRIP, 0, static_cast<GLsizei>(Band.size()));
	}

	mContext->SetDepthWrite(true);
	mContext->EnableDepthTest(true);
	mContext->EnableColorBlend(false);
}

// use to show the hovered connections
void swView::DrawConnectionMarkers() const
{
	const swPreferences& Preferences = swGetPreferences();

	if (mConnectionMarkers.empty() || !Preferences.mConnectionPoints || !Preferences.mShadowLibraryEnabled)
		return;

	const int CircleSegments = 16;
	const float SymbolPixels = 6.0f * GetUIScale();
	const swMatrix44 CameraWorld = swMatrix44AffineInverse(mCamera->mWorldView);
	const swVector3 Right = swNormalize(swMultiply30(swVector3(1.0f, 0.0f, 0.0f), CameraWorld));
	const swVector3 Up = swNormalize(swMultiply30(swVector3(0.0f, 1.0f, 0.0f), CameraWorld));
	const swVector4 Color = swVector4FromColor(Preferences.mConnectionPointColor);

	const auto AddCircle = [](std::vector<swVector2>& Outline, float Radius, float From, float To, int Segments)
	{
		for (int Segment = 0; Segment <= Segments; Segment++)
		{
			const float Angle = From + (To - From) * Segment / Segments;
			Outline.emplace_back(cosf(Angle) * Radius, sinf(Angle) * Radius);
		}
	};

	mContext->SetLineWidth(Preferences.mLineWidth);
	mContext->SetMaterial(swMaterialType::UnlitColor);
	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(mCamera->mWorldView);
	mContext->SetProjectionMatrix(GetProjectionMatrix());
	mContext->EnableColorBlend(true);
	mContext->SetDepthWrite(false);

	// always on top of the parts

	mContext->EnableDepthTest(false);

	for (const swConnectionMarker& Marker : mConnectionMarkers)
	{
		swVector3 Screen = ProjectPoint(Marker.Position);
		const swVector3 ToCamera = swNormalize(UnprojectPoint(swVector3(Screen.x, Screen.y, 0.0f)) - UnprojectPoint(swVector3(Screen.x, Screen.y, 1.0f)));
		Screen.x += 1.0f;
		const float Pixel = swLength(UnprojectPoint(Screen) - Marker.Position);

		// edge-on openings fade out, back facing ones hide
		float Alpha = 1.0f;

		if (Marker.Kind == swConnectionKind::Cylinder)
		{
			const float Facing = swDot(Marker.Direction, ToCamera);
			Alpha = std::clamp((Marker.TwoSided ? fabsf(Facing) : Facing) * 3.0f, 0.0f, 1.0f);
		}

		if (Alpha <= 0.01f)
			continue;

		const bool Male = Marker.Gender == swConnectionGender::Male;

		// joints fill their own size
		const bool Joint = Marker.Kind == swConnectionKind::Clip || Marker.Kind == swConnectionKind::Finger || Marker.Kind == swConnectionKind::Ball;

		// a stud sized cylinder out of the opening, clips and fingers at their size
		if (Marker.Kind == swConnectionKind::Cylinder || Marker.Kind == swConnectionKind::Clip || Marker.Kind == swConnectionKind::Finger)
		{
			const float StudRadius = Joint ? Marker.Radius : 6.0f;
			const float StudHeight = Joint ? Marker.Length : 4.0f;
			const swVector3 Axis = swNormalize(Marker.Direction);
			const swVector3 Side = swNormalize(swCross(Axis, fabsf(Axis.z) < 0.9f ? swVector3(0.0f, 0.0f, 1.0f) : swVector3(1.0f, 0.0f, 0.0f)));
			const swVector3 Front = swCross(Axis, Side);

			// lift off the surface
			const swVector3 Base = Marker.Position + Axis * (Marker.TwoSided ? -StudHeight / 2.0f : 0.25f);
			const swVector3 Top = Base + Axis * StudHeight;
			std::vector<swVector3> Triangles, Lines;

			for (int Segment = 0; Segment < CircleSegments; Segment++)
			{
				const float Angle = 2.0f * SW_PI * Segment / CircleSegments;
				const float NextAngle = 2.0f * SW_PI * (Segment + 1) / CircleSegments;
				const swVector3 Spoke = (Side * cosf(Angle) + Front * sinf(Angle)) * StudRadius;
				const swVector3 NextSpoke = (Side * cosf(NextAngle) + Front * sinf(NextAngle)) * StudRadius;

				Lines.insert(Lines.end(), { Base + Spoke, Base + NextSpoke, Top + Spoke, Top + NextSpoke });

				// filled for male and joints, hollow for female
				if (Joint)
					Triangles.insert(Triangles.end(), { Base + Spoke, Base + NextSpoke, Top + Spoke, Top + Spoke, Base + NextSpoke, Top + NextSpoke });
				else if (Male)
					Triangles.insert(Triangles.end(), { Base + Spoke, Base + NextSpoke, Top + Spoke, Top + Spoke, Base + NextSpoke, Top + NextSpoke, Top, Top + Spoke, Top + NextSpoke });
				else if (Segment % (CircleSegments / 4) == 0)
					Lines.insert(Lines.end(), { Base + Spoke, Top + Spoke });
			}

			if (!Triangles.empty())
			{
				mContext->SetColor(swVector4(Color.x, Color.y, Color.z, Color.w * Alpha * 0.5f));
				mContext->SetVertexBufferPointer(Triangles.data());
				mContext->SetVertexFormatPosition(3);
				mContext->DrawPrimitives(GL_TRIANGLES, 0, static_cast<GLsizei>(Triangles.size()));
			}

			mContext->SetColor(swVector4(Color.x, Color.y, Color.z, Color.w * Alpha));
			mContext->SetVertexBufferPointer(Lines.data());
			mContext->SetVertexFormatPosition(3);
			mContext->DrawPrimitives(GL_LINES, 0, static_cast<GLsizei>(Lines.size()));
			continue;
		}

		// a ball at its size
		const float Size = Marker.Kind == swConnectionKind::Ball ? Marker.Radius : SymbolPixels * Pixel;
		const swVector3 Center = Marker.Kind == swConnectionKind::Ball ? Marker.Position : Marker.Position + ToCamera * ((Marker.TwoSided ? Marker.Radius : 0.0f) + Size);
		std::vector<swVector2> Outline, Inner;
		bool Closed = true;

		switch (Marker.Kind)
		{
		case swConnectionKind::Ball:
			AddCircle(Outline, 1.0f, 0.0f, 2.0f * SW_PI, CircleSegments);
			AddCircle(Inner, 0.5f, 0.0f, 2.0f * SW_PI, CircleSegments);
			break;

		case swConnectionKind::Finger:
			Outline = { { 1.0f, 0.35f }, { -1.0f, 0.35f }, { -1.0f, -0.35f }, { 1.0f, -0.35f } };
			break;

		case swConnectionKind::Clip:
			AddCircle(Outline, 1.0f, SW_PI / 4.0f, 7.0f * SW_PI / 4.0f, CircleSegments);
			AddCircle(Inner, 0.55f, SW_PI / 4.0f, 7.0f * SW_PI / 4.0f, CircleSegments);
			Closed = false;
			break;

		case swConnectionKind::Cylinder:
			break;
		}

		const auto ToWorld = [&](const swVector2& Point)
		{
			return Center + Right * (Point.x * Size) + Up * (Point.y * Size);
		};

		std::vector<swVector3> Triangles, Lines;

		const auto AddOutline = [&](const std::vector<swVector2>& Points, bool Loop)
		{
			const size_t Count = Loop ? Points.size() : Points.size() - 1;

			for (size_t Index = 0; Index < Count; Index++)
			{
				Lines.push_back(ToWorld(Points[Index]));
				Lines.push_back(ToWorld(Points[(Index + 1) % Points.size()]));
			}
		};

		// filled for male, hollow for female
		if (!Male)
		{
			AddOutline(Outline, Closed);

			if (!Inner.empty())
				AddOutline(Inner, Closed);
		}
		else if (Closed)
		{
			const std::vector<swVector2>& Fill = Inner.empty() ? Outline : Inner;

			for (size_t Index = 0; Index < Fill.size(); Index++)
			{
				Triangles.push_back(Center);
				Triangles.push_back(ToWorld(Fill[Index]));
				Triangles.push_back(ToWorld(Fill[(Index + 1) % Fill.size()]));
			}

			if (!Inner.empty())
				AddOutline(Outline, true);
		}
		else
		{
			for (size_t Index = 0; Index + 1 < Outline.size(); Index++)
			{
				const swVector3 Corners[4] = { ToWorld(Outline[Index]), ToWorld(Outline[Index + 1]), ToWorld(Inner[Index]), ToWorld(Inner[Index + 1]) };
				Triangles.insert(Triangles.end(), { Corners[0], Corners[1], Corners[2], Corners[2], Corners[1], Corners[3] });
			}
		}

		if (!Triangles.empty())
		{
			mContext->SetColor(swVector4(Color.x, Color.y, Color.z, Color.w * Alpha * 0.5f));
			mContext->SetVertexBufferPointer(Triangles.data());
			mContext->SetVertexFormatPosition(3);
			mContext->DrawPrimitives(GL_TRIANGLES, 0, static_cast<GLsizei>(Triangles.size()));
		}

		mContext->SetColor(swVector4(Color.x, Color.y, Color.z, Color.w * Alpha));

		if (!Lines.empty())
		{
			mContext->SetVertexBufferPointer(Lines.data());
			mContext->SetVertexFormatPosition(3);
			mContext->DrawPrimitives(GL_LINES, 0, static_cast<GLsizei>(Lines.size()));
		}
	}

	mContext->EnableDepthTest(true);
	mContext->SetDepthWrite(true);
	mContext->EnableColorBlend(false);
}

void swView::DrawCutawayGizmo() const
{
	const int ConeSegments = 12;
	const float ConeStart = 0.75f;
	const float ConeRadius = 0.08f;
	const float BoxSize = 0.07f;
	float Verts[(3 * 2 + 3 * ConeSegments * 3 + 36) * 3];
	int VertexCount = 0;

	const auto AddVertex = [&Verts, &VertexCount](const swVector3& Point)
	{
		Verts[VertexCount * 3] = Point.x;
		Verts[VertexCount * 3 + 1] = Point.y;
		Verts[VertexCount * 3 + 2] = Point.z;
		VertexCount++;
	};

	const swVector3 Axes[3] = { swVector3(1.0f, 0.0f, 0.0f), swVector3(0.0f, 1.0f, 0.0f), swVector3(0.0f, 0.0f, 1.0f) };

	for (int AxisIndex = 0; AxisIndex < 3; AxisIndex++)
	{
		AddVertex(swVector3(0.0f, 0.0f, 0.0f));
		AddVertex(Axes[AxisIndex] * ConeStart);
	}

	for (int AxisIndex = 0; AxisIndex < 3; AxisIndex++)
	{
		const swVector3& Side = Axes[(AxisIndex + 1) % 3];
		const swVector3& Up = Axes[(AxisIndex + 2) % 3];

		for (int Segment = 0; Segment < ConeSegments; Segment++)
		{
			const float Angle1 = Segment * 2.0f * SW_PI / ConeSegments;
			const float Angle2 = (Segment + 1) * 2.0f * SW_PI / ConeSegments;

			AddVertex(Axes[AxisIndex]);
			AddVertex(Axes[AxisIndex] * ConeStart + (Side * cosf(Angle1) + Up * sinf(Angle1)) * ConeRadius);
			AddVertex(Axes[AxisIndex] * ConeStart + (Side * cosf(Angle2) + Up * sinf(Angle2)) * ConeRadius);
		}
	}

	for (int AxisIndex = 0; AxisIndex < 3; AxisIndex++)
	{
		const swVector3& Side = Axes[(AxisIndex + 1) % 3];
		const swVector3& Up = Axes[(AxisIndex + 2) % 3];

		for (float Face = -1.0f; Face <= 1.0f; Face += 2.0f)
		{
			const swVector3 Normal = Axes[AxisIndex] * Face * BoxSize;
			const swVector3 Corners[4] = { Normal + (-Side - Up) * BoxSize, Normal + (Side - Up) * BoxSize, Normal + (Side + Up) * BoxSize, Normal + (-Side + Up) * BoxSize };

			AddVertex(Corners[0]);
			AddVertex(Corners[1]);
			AddVertex(Corners[2]);
			AddVertex(Corners[0]);
			AddVertex(Corners[2]);
			AddVertex(Corners[3]);
		}
	}

	const int BoxStart = 6 + 3 * ConeSegments * 3;

	const swPreferences& Preferences = swGetPreferences();
	const float HandleLength = GetCutawayHandleLength();
	const swMatrix44 WorldMatrix(swVector4(mCutawayAxes[0] * HandleLength, 0.0f), swVector4(mCutawayAxes[1] * HandleLength, 0.0f), swVector4(mCutawayAxes[2] * HandleLength, 0.0f), swVector4(mCutawayCenter, 1.0f));
	const int ActiveHandle = mCutawayDragHandle != -1 ? mCutawayDragHandle : mCutawayHoverHandle;
	const quint32 AxisColors[3] = { Preferences.mAxisXColor, Preferences.mAxisYColor, Preferences.mAxisZColor };

	mContext->SetLineWidth(2.0f * GetUIScale());
	mContext->SetWorldMatrix(WorldMatrix);
	mContext->SetVertexBufferPointer(Verts);
	mContext->SetVertexFormatPosition(3);

	for (int AxisIndex = 0; AxisIndex < 3; AxisIndex++)
	{
		mContext->SetColor(swVector4FromColor(ActiveHandle == AxisIndex ? Preferences.mObjectFocusedColor : AxisColors[AxisIndex]));
		mContext->DrawPrimitives(GL_LINES, AxisIndex * 2, 2);
		mContext->DrawPrimitives(GL_TRIANGLES, 6 + AxisIndex * ConeSegments * 3, ConeSegments * 3);
	}

	// size knobs at each axis end
	for (int AxisIndex = 0; AxisIndex < 3; AxisIndex++)
	{
		const swVector3 Knob = mCutawayCenter + mCutawayAxes[AxisIndex] * mCutawaySize;

		mContext->SetWorldMatrix(swMatrix44(WorldMatrix[0], WorldMatrix[1], WorldMatrix[2], swVector4(Knob, 1.0f)));
		mContext->SetColor(swVector4FromColor(ActiveHandle == 4 + AxisIndex ? Preferences.mObjectFocusedColor : AxisColors[AxisIndex]));
		mContext->DrawPrimitives(GL_TRIANGLES, BoxStart, 36);
	}
	mContext->SetLineWidth(1.0f);
}

void swView::DrawSelectZoomRegionOverlay()
{
	mContext->SetMaterial(swMaterialType::UnlitColor);
	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(swMatrix44Translation(swVector3(0.375, 0.375, 0.0)));
	mContext->SetProjectionMatrix(swMatrix44Orthographic(0.0f, mWidth, 0.0f, mHeight, -1.0f, 1.0f));
	mContext->SetLineWidth(1.0f);

	mContext->EnableDepthTest(false);

	float pt1x = (float)mMouseDownX;
	float pt1y = (float)mMouseDownY;
	float pt2x = (float)mMouseX;
	float pt2y = (float)mMouseY;

	float Left, Right, Bottom, Top;

	if (pt1x < pt2x)
	{
		Left = pt1x;
		Right = pt2x;
	}
	else
	{
		Left = pt2x;
		Right = pt1x;
	}

	if (pt1y < pt2y)
	{
		Bottom = pt1y;
		Top = pt2y;
	}
	else
	{
		Bottom = pt2y;
		Top = pt1y;
	}

	Left = swMaximum(Left, 0.0f);
	Right = swMinimum(Right, mWidth - 1.0f);
	Bottom = swMaximum(Bottom, 0.0f);
	Top = swMinimum(Top, mHeight - 1.0f);

	float BorderX = swMinimum(2.0f, Right - Left);
	float BorderY = swMinimum(2.0f, Top - Bottom);

	float Verts[14][2] =
	{
		{ Left, Bottom },
		{ Left + BorderX, Bottom + BorderY },
		{ Right, Bottom },
		{ Right - BorderX, Bottom + BorderY },
		{ Right, Top },
		{ Right - BorderX, Top - BorderY },
		{ Left, Top },
		{ Left + BorderX, Top - BorderY },
		{ Left, Bottom },
		{ Left + BorderX, Bottom + BorderY },
		{ Left + BorderX, Bottom + BorderY },
		{ Right - BorderX, Bottom + BorderY },
		{ Left + BorderX, Top - BorderY },
		{ Right - BorderX, Top - BorderY },
	};

	mContext->SetVertexBufferPointer(Verts);
	mContext->SetVertexFormatPosition(2);

	const swPreferences& Preferences = swGetPreferences();

	mContext->SetColor(swVector4FromColor(Preferences.mMarqueeBorderColor));
	mContext->DrawPrimitives(GL_TRIANGLE_STRIP, 0, 10);

	if (SW_RGBA_ALPHA(Preferences.mMarqueeFillColor))
	{
		mContext->EnableColorBlend(true);
		mContext->SetColor(swVector4FromColor(Preferences.mMarqueeFillColor));
		mContext->DrawPrimitives(GL_TRIANGLE_STRIP, 10, 4);
		mContext->EnableColorBlend(false);
	}

	mContext->EnableDepthTest(true);
}

void swView::DrawRotateViewOverlay()
{
	int x, y, w, h;

	x = 0;
	y = 0;
	w = mWidth;
	h = mHeight;

	mContext->SetMaterial(swMaterialType::UnlitColor);
	mContext->SetWorldMatrix(swMatrix44Identity());
	mContext->SetViewMatrix(swMatrix44Translation(swVector3(0.375, 0.375, 0.0)));
	mContext->SetProjectionMatrix(swMatrix44Orthographic(0, w, 0, h, -1, 1));
	mContext->SetLineWidth(1.0f);

	mContext->EnableDepthTest(false);
	mContext->SetColor(swVector4FromColor(swGetPreferences().mOverlayColor));

	float Verts[32 * 16 * 2];
	float* CurVert = Verts;

	float r = swMinimum(w, h) * 0.35f;
	float cx = x + w / 2.0f;
	float cy = y + h / 2.0f;

	for (int i = 0; i < 32; i++)
	{
		*CurVert++ = cosf((float)i / 32.0f * (2.0f * SW_PI)) * r + cx;
		*CurVert++ = sinf((float)i / 32.0f * (2.0f * SW_PI)) * r + cy;
	}

	const float OverlayCameraSquareSize = swMaximum(8.0f, (w + h) / 200.0f);

	*CurVert++ = cx + OverlayCameraSquareSize; *CurVert++ = cy + r + OverlayCameraSquareSize;
	*CurVert++ = cx - OverlayCameraSquareSize; *CurVert++ = cy + r + OverlayCameraSquareSize;
	*CurVert++ = cx - OverlayCameraSquareSize; *CurVert++ = cy + r - OverlayCameraSquareSize;
	*CurVert++ = cx + OverlayCameraSquareSize; *CurVert++ = cy + r - OverlayCameraSquareSize;
	*CurVert++ = cx + OverlayCameraSquareSize; *CurVert++ = cy - r + OverlayCameraSquareSize;
	*CurVert++ = cx - OverlayCameraSquareSize; *CurVert++ = cy - r + OverlayCameraSquareSize;
	*CurVert++ = cx - OverlayCameraSquareSize; *CurVert++ = cy - r - OverlayCameraSquareSize;
	*CurVert++ = cx + OverlayCameraSquareSize; *CurVert++ = cy - r - OverlayCameraSquareSize;
	*CurVert++ = cx + r + OverlayCameraSquareSize; *CurVert++ = cy + OverlayCameraSquareSize;
	*CurVert++ = cx + r - OverlayCameraSquareSize; *CurVert++ = cy + OverlayCameraSquareSize;
	*CurVert++ = cx + r - OverlayCameraSquareSize; *CurVert++ = cy - OverlayCameraSquareSize;
	*CurVert++ = cx + r + OverlayCameraSquareSize; *CurVert++ = cy - OverlayCameraSquareSize;
	*CurVert++ = cx - r + OverlayCameraSquareSize; *CurVert++ = cy + OverlayCameraSquareSize;
	*CurVert++ = cx - r - OverlayCameraSquareSize; *CurVert++ = cy + OverlayCameraSquareSize;
	*CurVert++ = cx - r - OverlayCameraSquareSize; *CurVert++ = cy - OverlayCameraSquareSize;
	*CurVert++ = cx - r + OverlayCameraSquareSize; *CurVert++ = cy - OverlayCameraSquareSize;

	mContext->SetVertexBufferPointer(Verts);
	mContext->SetVertexFormatPosition(2);

	GLushort Indices[64 + 32] =
	{
		0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15, 16, 16,
		17, 17, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31, 0,
		32, 33, 33, 34, 34, 35, 35, 32, 36, 37, 37, 38, 38, 39, 39, 36,
		40, 41, 41, 42, 42, 43, 43, 40, 44, 45, 45, 46, 46, 47, 47, 44
	};

	mContext->SetIndexBufferPointer(Indices);
	mContext->DrawIndexedPrimitives(GL_LINES, 96, GL_UNSIGNED_SHORT, 0);

	mContext->EnableDepthTest(true);
}

// two rings per stud
constexpr float SW_GRID_STUD_RADII[] = { 6.0f, 4.0f };
constexpr int SW_GRID_STUD_RINGS = 2;
constexpr int SW_GRID_STUD_SEGMENTS = 24;

void swView::DrawGrid()
{
	const swPreferences& Preferences = swGetPreferences();

	// each grid has its own toggle
	const bool DrawBaseGrid = Preferences.mGridEnabled && (Preferences.mDrawGridStuds || Preferences.mDrawGridLines);
	const bool DrawGridHeight = Preferences.mDrawGridHeightXZ || Preferences.mDrawGridHeightYZ;
	const bool DrawGridAxes = (Preferences.mDrawGridAxisX || Preferences.mDrawGridAxisY || Preferences.mDrawGridAxisZ);

	if (!DrawBaseGrid && !DrawGridHeight && !DrawGridAxes)
		return;

	// ldraw units in ldu

	constexpr float StudSize = 20.0f;   // 1x1 brick width
	constexpr float BrickHeight = 24.0f;   // three plates
	constexpr float PlateHeight = 8.0f;

	// grid lines every spacing studs
	const int Spacing = swMaximum(Preferences.mGridLineSpacing, 1);

	// x and y in studs, z in plates
	int MinX = -1, MaxX = 1, MinY = -1, MaxY = 1, PlateMin = 0, PlateMax = static_cast<int>(BrickHeight / PlateHeight);
	swVector3 Min(FLT_MAX, FLT_MAX, FLT_MAX), Max(-FLT_MAX, -FLT_MAX, -FLT_MAX);

	bool GridSizeValid = mModel->GetVisiblePartsBoundingBox(Min, Max);
	bool DrawInsertPreview = std::any_of(mViews.begin(), mViews.end(), [](swView* View){ return View->mTrackTool == swTrackTool::Insert || View->mTrackTool == swTrackTool::VectorConnection; });

	if (DrawInsertPreview)
	{
		const swModel* PreviewModel = GetActiveModel();

		for (const swPreviewInsertPartInformation& PreviewInsertPartInfo : PreviewModel->GetPreviewInsertPartInfo())
		{
			swVector3 Points[8];
			swGetBoxCorners(PreviewInsertPartInfo.PartData->GetBoundingBox(), Points);
			swMatrix44 PreviewTransform = PreviewInsertPartInfo.Transform;

			if (PreviewModel != mModel)
				PreviewTransform = swMultiply(PreviewTransform, mActiveSubmodelTransform);

			for (int i = 0; i < 8; i++)
			{
				swVector3 Point = swMultiply31(Points[i], PreviewTransform);

				Min = swMinimum(Point, Min);
				Max = swMaximum(Point, Max);
			}

			GridSizeValid = true;
		}
	}

	// margins in studs and plates

	if (GridSizeValid)
	{
		swGrowGridExtent(Min[0], Max[0], StudSize, Preferences.mGridMargin, MinX, MaxX);
		swGrowGridExtent(Min[1], Max[1], StudSize, Preferences.mGridMargin, MinY, MaxY);
		swGrowGridExtent(Min[2], Max[2], PlateHeight, Preferences.mGridHeightMargin, PlateMin, PlateMax);
	}

	// lines on spacing multiples and the edges
	const auto GetGridLines = [Spacing](int Low, int High)
	{
		std::vector<int> Studs;

		for (int Stud = Low; Stud <= High; Stud++)
			if (Stud % Spacing == 0 || Stud == Low || Stud == High)
				Studs.push_back(Stud);

		return Studs;
	};

	const std::vector<int> LinesX = GetGridLines(MinX, MaxX);
	const std::vector<int> LinesY = GetGridLines(MinY, MaxY);
	const int LineVertexCount = 2 * static_cast<int>(LinesX.size() + LinesY.size());

	if (DrawBaseGrid && (!mGridBuffer.IsValid() || MinX != mGridSettings[0] || MinY != mGridSettings[1] || MaxX != mGridSettings[2] || MaxY != mGridSettings[3] ||
	    Spacing != mGridSettings[4] || (Preferences.mDrawGridStuds ? 1 : 0) != mGridSettings[5] || (Preferences.mDrawGridLines ? 1 : 0) != mGridSettings[6]))
	{
		int VertexBufferSize = 0;

		if (Preferences.mDrawGridStuds)
			VertexBufferSize += (MaxX - MinX) * SW_GRID_STUD_RINGS * SW_GRID_STUD_SEGMENTS * 2 * 3 * sizeof(float);

		if (Preferences.mDrawGridLines)
			VertexBufferSize += LineVertexCount * 3 * sizeof(float);

		float* Verts = nullptr;

		if (VertexBufferSize)
		{
			Verts = static_cast<float*>(malloc(VertexBufferSize));

			if (!Verts)
    			return;

            float* CurVert = Verts;

            // one row of stud outlines
            if (Preferences.mDrawGridStuds)
            {
                for (int Stud = MinX; Stud < MaxX; Stud++)
                {
                    const float CenterX = (Stud + 0.5f) * StudSize;

                    for (const float Radius : SW_GRID_STUD_RADII)
                    {
                        for (int Segment = 0; Segment < SW_GRID_STUD_SEGMENTS; Segment++)
                        {
                            for (int Side = 0; Side < 2; Side++)
                            {
                                const float Angle = (Segment + Side) * 2.0f * SW_PI / SW_GRID_STUD_SEGMENTS;

                                *CurVert++ = CenterX + cosf(Angle) * Radius;
                                *CurVert++ = sinf(Angle) * Radius;
                                *CurVert++ = 0.0f;
                            }
                        }
                    }
                }
            }

            if (Preferences.mDrawGridLines)
            {
                for (int Stud : LinesX)
                {
                    *CurVert++ = Stud * StudSize;
                    *CurVert++ = MinY * StudSize;
                    *CurVert++ = 0.0f;
                    *CurVert++ = Stud * StudSize;
                    *CurVert++ = MaxY * StudSize;
                    *CurVert++ = 0.0f;
                }

                for (int Stud : LinesY)
                {
                    *CurVert++ = MinX * StudSize;
                    *CurVert++ = Stud * StudSize;
                    *CurVert++ = 0.0f;
                    *CurVert++ = MaxX * StudSize;
                    *CurVert++ = Stud * StudSize;
                    *CurVert++ = 0.0f;
                }
            }
		}

		mGridSettings[0] = MinX;
		mGridSettings[1] = MinY;
		mGridSettings[2] = MaxX;
		mGridSettings[3] = MaxY;
		mGridSettings[4] = Spacing;
		mGridSettings[5] = (Preferences.mDrawGridStuds ? 1 : 0);
		mGridSettings[6] = (Preferences.mDrawGridLines ? 1 : 0);

		mContext->DestroyVertexBuffer(mGridBuffer);
		mGridBuffer = mContext->CreateVertexBuffer(VertexBufferSize, Verts);
		free(Verts);
	}

	int BufferOffset = 0;
	mContext->SetWorldMatrix(swMatrix44Identity());

	if (DrawBaseGrid)
		mContext->SetVertexBuffer(mGridBuffer);

	if (DrawBaseGrid && Preferences.mDrawGridStuds)
	{
		const int StudVertCount = (MaxX - MinX) * SW_GRID_STUD_RINGS * SW_GRID_STUD_SEGMENTS * 2;

		mContext->SetDepthWrite(false);
		mContext->EnableColorBlend(true);

		mContext->SetLineWidth(1.0f);
		mContext->SetMaterial(swMaterialType::UnlitColor);
		mContext->SetColor(swVector4FromColor(Preferences.mGridStudColor));
		mContext->SetVertexFormat(0, 3, 0, 0, 0, false);

		for (int Stud = MinY; Stud < MaxY; Stud++)
		{
			mContext->SetWorldMatrix(swMatrix44Translation(swVector3(0.0f, (Stud + 0.5f) * StudSize, 0.0f)));
			mContext->DrawPrimitives(GL_LINES, 0, StudVertCount);
		}

		mContext->SetWorldMatrix(swMatrix44Identity());
		mContext->EnableColorBlend(false);
		mContext->SetDepthWrite(true);

		BufferOffset = StudVertCount * 3 * sizeof(float);
	}

	if (DrawBaseGrid && Preferences.mDrawGridLines)
	{
		mContext->SetLineWidth(1.0f);
		mContext->SetMaterial(swMaterialType::UnlitColor);
		mContext->SetColor(swVector4FromColor(Preferences.mGridLineColor));

		mContext->SetVertexFormat(BufferOffset, 3, 0, 0, 0, false);
		mContext->DrawPrimitives(GL_LINES, 0, LineVertexCount);
	}

	struct swGridVertex
	{
		float x, y, z;
		quint32 Color;
	};

	// height grids span the plates
	const float Bottom = PlateMin * PlateHeight;
	const float Top = PlateMax * PlateHeight;
	std::vector<swGridVertex> AxisVerts;

	// use to add a two color axis line
	const auto AddAxisLine = [&AxisVerts, &Preferences](const swVector3& Start, const swVector3& End, int Axis)
	{
		const quint32 Colors[3] = { Preferences.mAxisXColor, Preferences.mAxisYColor, Preferences.mAxisZColor };
		const quint32 NegativeColors[3] = { Preferences.mAxisXNegativeColor, Preferences.mAxisYNegativeColor, Preferences.mAxisZNegativeColor };

		if (!Preferences.mDrawGridNegativeAxes || Start[Axis] >= 0.0f)
		{
			AxisVerts.push_back({ Start.x, Start.y, Start.z, Colors[Axis] });
			AxisVerts.push_back({ End.x, End.y, End.z, Colors[Axis] });
			return;
		}

		swVector3 Origin = Start;
		Origin[Axis] = 0.0f;
		AxisVerts.push_back({ Start.x, Start.y, Start.z, NegativeColors[Axis] });
		AxisVerts.push_back({ Origin.x, Origin.y, Origin.z, NegativeColors[Axis] });

		if (End[Axis] > 0.0f)
		{
			AxisVerts.push_back({ Origin.x, Origin.y, Origin.z, Colors[Axis] });
			AxisVerts.push_back({ End.x, End.y, End.z, Colors[Axis] });
		}
	};

	if (DrawGridHeight)
	{
		// vertical grids through or behind
		const float Left = MinX * StudSize;
		const float Right = MaxX * StudSize;
		const float Front = MinY * StudSize;
		const float Back = MaxY * StudSize;
		const swVector3 CameraPosition = mCamera->mPosition;
		const bool BehindModel = Preferences.mGridHeightBehindModel;

		std::vector<swVector3> Lines;

		if (Preferences.mDrawGridHeightXZ)
		{
			const float Y = !BehindModel ? 0.0f : CameraPosition.y > (Front + Back) * 0.5f ? Front : Back;

			for (int Stud : LinesX)
			{
				Lines.emplace_back(Stud * StudSize, Y, Bottom);
				Lines.emplace_back(Stud * StudSize, Y, Top);
			}

			for (int Plate = PlateMin; Plate <= PlateMax; Plate++)
			{
				Lines.emplace_back(Left, Y, Plate * PlateHeight);
				Lines.emplace_back(Right, Y, Plate * PlateHeight);
			}

			if (Preferences.mDrawGridAxisZ)
				AddAxisLine(swVector3(0.0f, Y, Bottom), swVector3(0.0f, Y, Top), 2);
		}

		if (Preferences.mDrawGridHeightYZ)
		{
			const float X = !BehindModel ? 0.0f : CameraPosition.x > (Left + Right) * 0.5f ? Left : Right;

			for (int Stud : LinesY)
			{
				Lines.emplace_back(X, Stud * StudSize, Bottom);
				Lines.emplace_back(X, Stud * StudSize, Top);
			}

			for (int Plate = PlateMin; Plate <= PlateMax; Plate++)
			{
				Lines.emplace_back(X, Front, Plate * PlateHeight);
				Lines.emplace_back(X, Back, Plate * PlateHeight);
			}

			// skip the drawn z axis line
			if (Preferences.mDrawGridAxisZ && (BehindModel || !Preferences.mDrawGridHeightXZ))
				AddAxisLine(swVector3(X, 0.0f, Bottom), swVector3(X, 0.0f, Top), 2);
		}

		mContext->SetLineWidth(1.0f);
		mContext->SetMaterial(swMaterialType::UnlitColor);
		mContext->SetColor(swVector4FromColor(Preferences.mGridLineColor));
		mContext->SetVertexBufferPointer(Lines.data());
		mContext->SetVertexFormat(0, 3, 0, 0, 0, false);
		mContext->DrawPrimitives(GL_LINES, 0, static_cast<int>(Lines.size()));
	}

	if (Preferences.mDrawGridAxisY)
		AddAxisLine(swVector3(0.0f, MinY * StudSize, 0.0f), swVector3(0.0f, MaxY * StudSize, 0.0f), 1);

	if (Preferences.mDrawGridAxisX)
		AddAxisLine(swVector3(MinX * StudSize, 0.0f, 0.0f), swVector3(MaxX * StudSize, 0.0f, 0.0f), 0);

	// height grids own their z lines
	if (Preferences.mDrawGridAxisZ && !DrawGridHeight)
		AddAxisLine(swVector3(0.0f, 0.0f, Bottom), swVector3(0.0f, 0.0f, Top), 2);

	if (!AxisVerts.empty())
	{
		mContext->SetLineWidth(1.0f);
		mContext->SetMaterial(swMaterialType::UnlitVertexColor);
		mContext->SetVertexBufferPointer(AxisVerts.data());
		mContext->SetVertexFormat(0, 3, 0, 0, 4, false);

		mContext->DrawPrimitives(GL_LINES, 0, static_cast<int>(AxisVerts.size()));
	}
}
