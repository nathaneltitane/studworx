#pragma once

#include "sw_math.h"

enum class swConnectionGender
{
	Male,
	Female
};

// Shadow library section shapes.
enum class swConnectionShape
{
	Round,
	Axle,
	Square,
	ExtensionStart,
	ExtensionEnd
};

struct swConnectionSection
{
	swConnectionShape Shape;
	float Radius;
	float Length;
};

// The sub-file scaling a shape survives.
enum class swConnectionScale
{
	None,
	Length,
	Radius,
	LengthOrRadius
};

// Clips take bars, balls take sockets, fingers fill gaps.
enum class swConnectionKind
{
	Cylinder,
	Clip,
	Finger,
	Ball
};

struct swConnectionCylinder
{
	swConnectionKind Kind = swConnectionKind::Cylinder;

	// The shape runs along -Y in part coordinates.
	swMatrix44 Transform;
	swConnectionGender Gender;
	std::vector<swConnectionSection> Sections;
	QString Id;
	QString Group;
	bool Center;

	// The end at the position.
	bool ClosedStart;
	bool ClosedEnd;
	swConnectionScale Scale;

	// Mirroring flips a radius axis.
	bool InheritMirrored;

	float GetLength() const
	{
		float Length = 0.0f;

		for (const swConnectionSection& Section : Sections)
			Length += Section.Length;

		return Length;
	}

	float GetRadius() const
	{
		float Radius = 0.0f;

		for (const swConnectionSection& Section : Sections)
			Radius = std::max(Radius, Section.Radius);

		return Radius;
	}

	// Start and end along the shape axis.
	std::pair<float, float> GetExtent() const
	{
		const float Length = GetLength();

		return Center ? std::make_pair(-Length / 2.0f, Length / 2.0f) : std::make_pair(0.0f, Length);
	}
};

// The shapes of each library part.
typedef std::vector<std::pair<const std::vector<swConnectionCylinder>*, swMatrix44>> swConnectionShapes;

// Which way a dragged part goes into a connection.
enum class swConnectionSide
{
	// the grabbed end into the opening under the pointer
	GrabAndPointer,
	// whichever side needs the smaller turn
	LeastTurn,
	// always from the front of the target shape
	FrontOnly,
	Count
};

// A connection point shown on the hovered part.
struct swConnectionMarker
{
	swVector3 Position;

	// Points out of the opening.
	swVector3 Direction;
	swConnectionGender Gender;
	swConnectionKind Kind;
	swConnectionShape Shape;
	float Radius;
	float Length;

	// Closed at both ends, seen from either side.
	bool TwoSided;

	bool operator==(const swConnectionMarker& Other) const
	{
		return Position == Other.Position && Direction == Other.Direction && Gender == Other.Gender && Kind == Other.Kind && Shape == Other.Shape && TwoSided == Other.TwoSided;
	}
};

// An opening picked for a vector connection.
struct swConnectionEnd
{
	const swConnectionCylinder* Cylinder = nullptr;

	// The transform of the shape list it came from.
	swMatrix44 Transform;
	bool AtStart = false;
	swConnectionMarker Marker;
};

// A seat found for a moving part.
struct swConnectionSnap
{
	// The new part world.
	swMatrix44 Transform;

	// The seated moving shape, part local.
	swMatrix44 Frame;
	const swConnectionCylinder* Cylinder = nullptr;

	// Every seat is round and on one axis.
	bool Hinge = false;
};

// How connection shapes fit together.
class swConnectivity
{
public:
	// The open ends within Range of Point, at most Count of each gender, nearest first.
	static std::vector<swConnectionMarker> GetMarkers(const swConnectionShapes& Shapes, const swVector3& Point, float Range, size_t Count, const std::function<bool(const swConnectionEnd&)>& Accept = nullptr);

	static bool AreCompatible(const swConnectionCylinder& a, const swConnectionCylinder& b);

	// Tells if any shapes are seated together.
	static bool AreConnected(const std::vector<swConnectionCylinder>& Cylinders, const swMatrix44& Transform, const std::vector<swConnectionCylinder>& OtherCylinders, const swMatrix44& OtherTransform);
	static bool AreConnected(const swConnectionShapes& Shapes, const swConnectionShapes& OtherShapes);

	// Gives the axis and the position of the first seated pair.
	static bool GetConnectionAxis(const swConnectionShapes& Shapes, const swConnectionShapes& OtherShapes, swVector3& Axis, swVector3& Point);

	// Grows Box to hold the shapes.
	static void AddToBoundingBox(const std::vector<swConnectionCylinder>& Cylinders, const swMatrix44& Transform, swBoundingBox& Box);

	// Seats a part shape on the target shape nearest Point, within Range, turned to fit in quarter turns.
	static const swConnectionCylinder* FindGrabbed(const swConnectionShapes& Shapes, const swVector3& Grab);
	static bool FindSnap(const swConnectionShapes& MovingShapes, const swMatrix44& MovingTransform, const swConnectionShapes& TargetShapes, const swVector3& Point, float Range, swConnectionSnap& Snap, const std::optional<swVector3>& Grab = std::nullopt, swConnectionSide Side = swConnectionSide::FrontOnly);

	// The offsets where a male shape fits.
	static std::vector<std::pair<float, float>> GetInsertRanges(const swConnectionCylinder& Male, const swConnectionCylinder& Female);

	// The opening nearest Point within Range that Accept takes.
	static bool FindEnd(const swConnectionShapes& Shapes, const swVector3& Point, float Range, swConnectionEnd& End, const std::function<bool(const swConnectionEnd&)>& Accept = nullptr);

	// Seats the moving opening, part local, into the target opening, turned by quarter turns.
	static bool SeatEnd(const swConnectionShapes& MovingShapes, const swMatrix44& MovingTransform, const swConnectionEnd& Moving, const swConnectionShapes& TargetShapes, const swConnectionEnd& Target, int QuarterTurns, swConnectionSnap& Snap);

	// The same shape seen from its other end.
	static swConnectionCylinder GetReversed(const swConnectionCylinder& Cylinder);
	static swMatrix44 GetReversedFrame(const swConnectionCylinder& Cylinder, const swMatrix44& Frame);

private:
	static void SetHinge(const swConnectionShapes& MovingShapes, const swConnectionShapes& TargetShapes, swConnectionSnap& Snap);
	static bool AreSectionsCompatible(const swConnectionSection& Male, const swConnectionSection& Female);
	static bool FitsAt(const swConnectionCylinder& Male, const swConnectionCylinder& Female, float Offset);
	static bool FindSeat(const std::vector<swConnectionCylinder>& Cylinders, const swMatrix44& Transform, const std::vector<swConnectionCylinder>& OtherCylinders, const swMatrix44& OtherTransform, swMatrix44* SeatFrame);
	static bool IsSeated(const swConnectionCylinder& Cylinder, const swMatrix44& Frame, const swConnectionCylinder& Other, const swMatrix44& OtherFrame);
};
