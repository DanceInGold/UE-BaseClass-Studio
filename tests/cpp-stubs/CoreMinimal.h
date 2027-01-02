// Stub: nur, was der generierte Code braucht. Kein echtes Unreal.
#pragma once
#include <cstdint>
#include <cmath>
#include <utility>
#include <vector>
#include <limits>
#include <functional>
#include <type_traits>
#include <initializer_list>

typedef int32_t int32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;
typedef char16_t TCHAR;

#define UE_ARRAY_COUNT(Array) (sizeof(Array) / sizeof((Array)[0]))
#define TEXT(x) u##x
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UMETA(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
class UClass;
#define GENERATED_BODY(...)
#define ENABLE_DRAW_DEBUG 1
#define WITH_EDITOR 1
/** Wie in Unreal: übersetzt nur, wenn es den Member gibt. */
#define GET_MEMBER_NAME_CHECKED(ClassName, MemberName) (static_cast<void>(sizeof(&static_cast<ClassName*>(nullptr)->MemberName)), FName(TEXT(#MemberName)))
#define WITH_EDITORONLY_DATA 1
#define UE_BUILD_SHIPPING 0
enum { INDEX_NONE = -1 };
#define MAX_int32 (std::numeric_limits<int32>::max())
#define KINDA_SMALL_NUMBER (1.e-4f)
#define UE_DOUBLE_PI (3.141592653589793238462643383279502884197169399)
#define UE_DOUBLE_TWO_PI (6.283185307179586476925286766559)
#define UE_DOUBLE_HALF_PI (1.57079632679489661923)
#define UE_PI (3.1415926535897932f)
/** Wertet die Argumente aus, ohne dass ein Komma-Ausdruck mit unbenutzten Werten entsteht. */
template <typename... Args>
inline void BcsIgnoreLogArgs(const Args&...) {}
#define UE_LOG(Category, Verbosity, Format, ...) BcsIgnoreLogArgs(Format __VA_OPT__(,) __VA_ARGS__)

struct FLogCategory {};
inline FLogCategory LogTemp;
#define DECLARE_LOG_CATEGORY_EXTERN(CategoryName, DefaultVerbosity, CompileTimeVerbosity) extern FLogCategory CategoryName
#define DEFINE_LOG_CATEGORY(CategoryName) FLogCategory CategoryName
#define TCHAR_TO_UTF8(Text) ""
#define UTF8_TO_TCHAR(Text) TEXT("")
#define ANSI_TO_TCHAR(Text) (static_cast<void>(static_cast<const char*>(Text)), TEXT(""))

namespace ESearchCase
{
	enum Type { CaseSensitive, IgnoreCase };
}

template <typename T> class TArray;

class FString
{
public:
	FString() = default;
	FString(const TCHAR*) {}
	const TCHAR* operator*() const { return u""; }
	bool IsEmpty() const { return true; }
	int32 Len() const { return 0; }
	TCHAR operator[](int32) const { return 0; }
	FString& AppendChar(TCHAR) { return *this; }
	bool Contains(const FString&) const { return false; }
	template <typename... Args>
	static FString Printf(const TCHAR*, Args...) { return FString(); }
	bool operator==(const FString&) const { return true; }
	bool operator!=(const FString&) const { return false; }
	FString& operator+=(const FString&) { return *this; }
	void Reset() {}
	bool Split(const FString&, FString* Left, FString* Right) const { return false; }
	bool RemoveFromEnd(const FString&) { return false; }
	FString Replace(const TCHAR*, const TCHAR*) const { return *this; }
	bool IsNumeric() const { return false; }
	bool StartsWith(const FString&) const { return false; }
	bool MatchesWildcard(const FString&, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase) const { return false; }
	FString RightChop(int32) const { return FString(); }
	bool FindLastChar(TCHAR InChar, int32& Index) const { return false; }
	FString Left(int32) const { return FString(); }
	FString RightPad(int32) const { return *this; }
	FString ToUpper() const { return *this; }
	FString TrimStartAndEnd() const { return *this; }
	int32 ParseIntoArray(TArray<FString>& OutArray, const TCHAR* Delimiter, bool bCullEmpty = true) const { return 0; }
	friend FString operator+(const FString& A, const FString&) { return A; }
	bool Equals(const FString&, ESearchCase::Type SearchCase = ESearchCase::CaseSensitive) const { return false; }
	bool operator<(const FString&) const { return false; }
	static FString FromInt(int32) { return FString(); }
	template <typename RangeType> static FString Join(const RangeType& Range, const TCHAR* Separator) { return FString(); }
};

enum EName { NAME_None };

class FName
{
public:
	FName() = default;
	FName(const TCHAR*) {}
	FName(EName) {}
	FName(const TCHAR*, int32 InNumber) {}
	FString ToString() const { return FString(); }
	bool IsNone() const { return false; }
	bool operator==(const FName&) const { return true; }
	bool operator!=(const FName&) const { return false; }
};

/** Ersetzt UE_LOG von oben: wertet alle Argumente aus, ohne dass g++ über den Komma-Operator warnt. */
template <typename... Args>
inline void BcsLogStub(Args&&...) {}
#undef UE_LOG
#define UE_LOG(Category, Verbosity, Format, ...) BcsLogStub(Category, Format __VA_OPT__(,) __VA_ARGS__)

struct FCString
{
	static float Atof(const TCHAR*) { return 0.f; }
	static double Atod(const TCHAR*) { return 0.0; }
	static int32 Atoi(const TCHAR*) { return 0; }
};

struct FNumberFormattingOptions
{
	int32 MinimumFractionalDigits = 0;
	int32 MaximumFractionalDigits = 3;
};

class FText
{
public:
	static FText FromString(const FString&) { return FText(); }
	static FText FromName(const FName&) { return FText(); }
	static const FText& GetEmpty() { static const FText Empty; return Empty; }
	FString ToString() const { return FString(); }
	bool IsEmpty() const { return true; }
	template <typename T>
	static FText AsNumber(T, const FNumberFormattingOptions* = nullptr)
	{
		static_assert(std::is_arithmetic_v<T>, "AsNumber braucht eine Zahl");
		return FText();
	}
	/** In Unreal mit FFormatNamedArguments, einer TMap<FString, FFormatArgumentValue>. */
	template <typename ArgsT>
	static FText Format(const FText&, const ArgsT&) { return FText(); }
};

/** Wert eines benannten Arguments von FText::Format: Zahl oder Text. */
struct FFormatArgumentValue
{
	FFormatArgumentValue(int32) {}
	FFormatArgumentValue(float) {}
	FFormatArgumentValue(double) {}
	FFormatArgumentValue(const FText&) {}
};

/** In Unreal TMap<FString, FFormatArgumentValue>. */
class FFormatNamedArguments
{
public:
	void Add(const FString&, const FFormatArgumentValue&) {}
};

struct FQuat;
struct FRotator;

struct FVector
{
	double X = 0, Y = 0, Z = 0;
	FVector() = default;
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	explicit FVector(double InF) : X(InF), Y(InF), Z(InF) {}
	static double Dist2D(const FVector&, const FVector&) { return 0; }
	static double DistSquared2D(const FVector&, const FVector&) { return 0; }
	double SizeSquared() const { return 0; }
	bool Equals(const FVector&, double Tolerance = 1.e-4) const { return true; }
	FVector GetSafeNormal2D() const { return *this; }
	double operator|(const FVector&) const { return 0; }
	FVector operator/(double) const { return *this; }
	FVector& operator-=(const FVector&) { return *this; }
	static const FVector ZeroVector;
	static const FVector OneVector;
	static const FVector ForwardVector;
	static const FVector UpVector;
	static double Dist(const FVector&, const FVector&) { return 0; }
	static double DistSquared(const FVector&, const FVector&) { return 0; }
	static double DotProduct(const FVector&, const FVector&) { return 0; }
	static FVector CrossProduct(const FVector& A, const FVector&) { return A; }
	FVector operator-(const FVector&) const { return *this; }
	FVector operator-() const { return *this; }
	FVector operator+(const FVector&) const { return *this; }
	FVector operator*(double) const { return *this; }
	FVector& operator+=(const FVector&) { return *this; }
	bool operator!=(const FVector&) const { return false; }
	FVector GetClampedToMaxSize(double) const { return *this; }
	FVector GetSafeNormal() const { return *this; }
	bool IsNearlyZero(double Tolerance = 1.e-4) const { return false; }
	bool IsZero() const { return false; }
	double Size() const { return 0; }
	double Size2D() const { return 0; }
	FRotator Rotation() const;
	FString ToString() const { return FString(); }
	FString ToCompactString() const { return FString(); }
};
inline const FVector FVector::ZeroVector;
inline const FVector FVector::OneVector;
inline const FVector FVector::ForwardVector;
inline const FVector FVector::UpVector;

struct FRotator
{
	double Pitch = 0, Yaw = 0, Roll = 0;
	FRotator() = default;
	FRotator(double InPitch, double InYaw, double InRoll) : Pitch(InPitch), Yaw(InYaw), Roll(InRoll) {}
	static const FRotator ZeroRotator;
	static float NormalizeAxis(float A) { return A; }
	static double NormalizeAxis(double A) { return A; }
	static double ClampAxis(double A) { return A; }
	FVector UnrotateVector(const FVector& V) const { return V; }
	FVector RotateVector(const FVector& V) const { return V; }
	FQuat Quaternion() const;
	FVector Vector() const { return FVector(); }
	bool operator!=(const FRotator&) const { return false; }
	FString ToString() const { return FString(); }
};
inline const FRotator FRotator::ZeroRotator;

struct FMatrix
{
	FMatrix(const FVector& InX, const FVector& InY, const FVector& InZ, const FVector& InW) {}
};

struct FQuat
{
	FQuat() = default;
	explicit FQuat(const FMatrix&) {}
	FQuat(const FVector& Axis, double AngleRad) {}
	static const FQuat Identity;
	static FQuat Slerp(const FQuat& A, const FQuat& B, float Alpha) { return A; }
	FQuat operator*(const FQuat&) const { return *this; }
	FRotator Rotator() const { return FRotator(); }
	FQuat Inverse() const { return *this; }
	FVector RotateVector(const FVector& V) const { return V; }
	FVector GetForwardVector() const { return FVector(); }
	FVector GetUpVector() const { return FVector(); }
};
inline const FQuat FQuat::Identity;
inline FQuat FRotator::Quaternion() const { return FQuat(); }
inline FRotator FVector::Rotation() const { return FRotator(); }

namespace EAxis
{
	enum Type : int { None, X, Y, Z };
}

struct FTransform
{
	FTransform() = default;
	static const FTransform Identity;
	explicit FTransform(const FQuat&) {}
	explicit FTransform(const FVector&) {}
	FTransform(const FQuat&, const FVector&, const FVector&) {}
	FTransform(const FQuat&, const FVector&) {}
	FTransform(const FRotator&, const FVector&) {}
	FTransform(const FRotator&, const FVector&, const FVector&) {}
	FQuat InverseTransformRotation(const FQuat& Q) const { return Q; }
	FTransform operator*(const FTransform&) const { return *this; }
	FVector GetLocation() const { return FVector(); }
	void SetLocation(const FVector&) {}
	FQuat GetRotation() const { return FQuat(); }
	FVector TransformVectorNoScale(const FVector& V) const { return V; }
	FVector InverseTransformVector(const FVector& V) const { return V; }
	FVector InverseTransformVectorNoScale(const FVector& V) const { return V; }
	FVector TransformPosition(const FVector& V) const { return V; }
	FVector InverseTransformPosition(const FVector& V) const { return V; }
	FVector InverseTransformPositionNoScale(const FVector& V) const { return V; }
	FTransform GetRelativeTransform(const FTransform&) const { return *this; }
	FRotator Rotator() const { return FRotator(); }
	FVector GetScale3D() const { return FVector(); }
	FVector GetUnitAxis(EAxis::Type) const { return FVector(); }
};
inline const FTransform FTransform::Identity;

enum EForceInit { ForceInit, ForceInitToZero };
struct FBox
{
	FVector Min;
	FVector Max;
	uint8 IsValid = 0;
	FBox() {}
	explicit FBox(EForceInit) {}
	FBox(const FVector&, const FVector&) {}
	FVector GetSize() const { return FVector(); }
	FBox& operator+=(const FBox&) { return *this; }
	FBox& operator+=(const FVector&) { return *this; }
	FBox TransformBy(const FTransform&) const { return *this; }
	FBox ShiftBy(const FVector&) const { return *this; }
	FVector GetCenter() const { return FVector(); }
	FVector GetExtent() const { return FVector(); }
	bool IsInsideOrOn(const FVector& In) const { return false; }
	double ComputeSquaredDistanceToPoint(const FVector& Point) const { return 0.0; }
};

struct FRotationMatrix
{
	explicit FRotationMatrix(const FRotator&) {}
	static FRotationMatrix MakeFromXZ(const FVector&, const FVector&) { return FRotationMatrix(FRotator()); }
	FQuat ToQuat() const { return FQuat(); }
	FVector GetUnitAxis(EAxis::Type) const { return FVector(); }
};

template <typename T> inline void Swap(T& A, T& B) { T Temp = A; A = B; B = Temp; }

struct FIntPoint
{
	int32 X = 0, Y = 0;
	FIntPoint() = default;
	FIntPoint(int32 InX, int32 InY) : X(InX), Y(InY) {}
};
struct FVector2D
{
	double X = 0, Y = 0;
	FVector2D() = default;
	FVector2D(double InX, double InY) : X(InX), Y(InY) {}
	bool operator!=(const FVector2D&) const { return false; }
	static const FVector2D ZeroVector;
	static double Distance(const FVector2D&, const FVector2D&) { return 0; }
	static double DistSquared(const FVector2D&, const FVector2D&) { return 0; }
	FVector2D operator/(double) const { return *this; }
	bool Equals(const FVector2D&, double Tolerance = 1.e-4) const { return true; }
	FVector2D& operator+=(const FVector2D&) { return *this; }
	double Size() const { return 0; }
	FVector2D operator-(const FVector2D&) const { return *this; }
	FVector2D operator+(const FVector2D&) const { return *this; }
	FVector2D operator*(double) const { return *this; }
};
inline const FVector2D FVector2D::ZeroVector;

struct FVector4
{
	double X = 0, Y = 0, Z = 0, W = 0;
	FVector4() = default;
	FVector4(double InX, double InY, double InZ, double InW) : X(InX), Y(InY), Z(InZ), W(InW) {}
	bool operator!=(const FVector4&) const { return false; }
};

/** Wie in Unreal: Vektor mit float, nur explizit aus FVector2D. */
struct FVector3f
{
	float X = 0.f;
	float Y = 0.f;
	float Z = 0.f;
	explicit operator FVector() const { return FVector(X, Y, Z); }
};

struct FVector2f
{
	float X = 0.f, Y = 0.f;
	FVector2f() = default;
	FVector2f(float InX, float InY) : X(InX), Y(InY) {}
	explicit FVector2f(const FVector2D& V) : X(static_cast<float>(V.X)), Y(static_cast<float>(V.Y)) {}
};

template <typename T>
struct TOptional
{
	TOptional() = default;
	TOptional(const T&) {}
	bool IsSet() const { return false; }
	const T& GetValue() const { static T Value{}; return Value; }
};

struct FLinearColor
{
	float R = 0, G = 0, B = 0, A = 1;
	FLinearColor() = default;
	FLinearColor(float InR, float InG, float InB, float InA = 1.f) : R(InR), G(InG), B(InB), A(InA) {}
	explicit FLinearColor(const FVector& V) : R(static_cast<float>(V.X)), G(static_cast<float>(V.Y)), B(static_cast<float>(V.Z)) {}
	struct FColor ToFColor(bool bSRGB) const;
	FString ToString() const;
	FLinearColor& operator+=(const FLinearColor&) { return *this; }
	FLinearColor operator*(float) const { return *this; }
	FLinearColor operator+(const FLinearColor&) const { return *this; }
	FLinearColor operator-(const FLinearColor&) const { return *this; }
	bool Equals(const FLinearColor&, float = 0.0001f) const { return false; }
	static const FLinearColor Black;
	static const FLinearColor White;
};
inline FLinearColor operator*(float, const FLinearColor& Color) { return Color; }
inline FString FLinearColor::ToString() const { return FString(); }
inline const FLinearColor FLinearColor::Black;
inline const FLinearColor FLinearColor::White;

struct FColor
{
	uint8 R = 0;
	uint8 G = 0;
	uint8 B = 0;
	uint8 A = 0;
	FColor() = default;
	FColor(uint8 InR, uint8 InG, uint8 InB, uint8 InA = 255) : R(InR), G(InG), B(InB), A(InA) {}
	static const FColor Cyan;
	static const FColor Red;
	static const FColor Green;
	static const FColor Blue;
	static const FColor Orange;
	static const FColor White;
	static const FColor Yellow;
	static const FColor Magenta;
};
inline FColor FLinearColor::ToFColor(bool bSRGB) const { return FColor(); }
inline const FColor FColor::Magenta;
inline const FColor FColor::Cyan;
inline const FColor FColor::Red;
inline const FColor FColor::Green;
inline const FColor FColor::Blue;
inline const FColor FColor::Orange;
inline const FColor FColor::White;
inline const FColor FColor::Yellow;

struct FMath
{
	template <typename T> static T Clamp(T V, T Lo, T Hi) { return V < Lo ? Lo : (V > Hi ? Hi : V); }
	template <typename T> static T Max(T A, T B) { return A > B ? A : B; }
	template <typename T> static T Min(T A, T B) { return A < B ? A : B; }
	template <typename T> static T Square(T A) { return A * A; }
	template <typename T> static T Abs(T A) { return A < 0 ? -A : A; }
	static bool IsNearlyEqual(float A, float B, float Tolerance = 1.e-4f) { return std::fabs(A - B) <= Tolerance; }
	static bool IsNearlyEqual(double A, double B, double Tolerance = 1.e-4) { return std::fabs(A - B) <= Tolerance; }
	static double Fmod(double A, double B) { return std::fmod(A, B); }
	/** In Unreal per RESOLVE_FLOAT_AMBIGUITY_2_ARGS: double und float gemischt rechnet mit double. */
	template <typename TypeA, typename TypeB, std::enable_if_t<!std::is_same_v<TypeA, TypeB>, int> = 0>
	static double Fmod(TypeA A, TypeB B) { return std::fmod(static_cast<double>(A), static_cast<double>(B)); }
	static double Pow(double A, double B) { return std::pow(A, B); }
	static double Frac(double A) { return A - std::floor(A); }
	static FRotator RInterpTo(const FRotator& Current, const FRotator& Target, float DeltaTime, float Speed) { return Target; }
	static float Fmod(float A, float B) { return std::fmod(A, B); }
	static float Cos(float A) { return std::cos(A); }
	static double Cos(double A) { return std::cos(A); }
	static double Sin(double A) { return std::sin(A); }
	static double Acos(double) { return 0; }
	static double Atan2(double Y, double X) { return std::atan2(Y, X); }
	static double Atan(double A) { return std::atan(A); }
	static double Loge(double A) { return std::log(A); }
	static double Exp(double A) { return std::exp(A); }
	static double FloorToDouble(double A) { return std::floor(A); }
	static double CeilToDouble(double A) { return std::ceil(A); }
	static double RoundToDouble(double A) { return std::floor(A + 0.5); }
	static double FRandRange(double Lo, double Hi) { return Lo; }
	static int32 RandRange(int32 Min, int32 Max) { return Min; }
	static double Tan(double A) { return std::tan(A); }
	static float DegreesToRadians(float A) { return A; }
	static double DegreesToRadians(double A) { return A; }
	static double RadiansToDegrees(double A) { return A; }
	template <typename T> static T Sign(T A) { return A > 0 ? T(1) : (A < 0 ? T(-1) : T(0)); }
	template <typename T> static T Min3(T A, T B, T C) { return Min(Min(A, B), C); }
	template <typename T> static T Max3(T A, T B, T C) { return Max(Max(A, B), C); }
	static float Sqrt(float A) { return std::sqrt(A); }
	static double Sqrt(double A) { return std::sqrt(A); }
	static int32 TruncToInt(float A) { return static_cast<int32>(A); }
	static int32 FloorToInt(float A) { return static_cast<int32>(std::floor(A)); }
	static int32 CeilToInt(float A) { return static_cast<int32>(std::ceil(A)); }
	static int32 CeilToInt32(double A) { return static_cast<int32>(std::ceil(A)); }
	static int32 RoundToInt32(double A) { return static_cast<int32>(std::lround(A)); }
	static int64 RoundToInt64(double A) { return std::llround(A); }
	static int32 RoundToInt(float A) { return static_cast<int32>(std::lround(A)); }
	static float FindDeltaAngleDegrees(float A1, float A2) { return A2 - A1; }
	template <typename T> static T InterpEaseInOut(T A, T B, float Alpha, float Exp) { return B; }
	template <typename T> static T InterpEaseOut(T A, T B, float Alpha, float Exp) { return B; }
	static float Exp(float Value) { return 1.f; }
	static float Pow(float A, float B) { return std::pow(A, B); }
	static float FRand() { return 0.5f; }
	static float FRandRange(float Lo, float Hi) { return Lo; }
	template <typename T, typename U> static T Lerp(const T& A, const T& B, const U& Alpha) { return A; }
	static FVector VRandCone(const FVector& Dir, float ConeHalfAngleRad) { return Dir; }
	static FVector VRand() { return FVector(); }
	static float FInterpConstantTo(float Current, float Target, float DeltaTime, float Speed) { return Target; }
	static float FInterpTo(float Current, float Target, float DeltaTime, float Speed) { return Target; }
	static FVector VInterpTo(const FVector& Current, const FVector& Target, float DeltaTime, float Speed) { return Target; }
	static bool IsNearlyZero(float A, float Tolerance = 1.e-8f) { return std::fabs(A) <= Tolerance; }
	static float SmoothStep(float A, float B, float X) { return X; }
	static double ClampAngle(double A, double Lo, double Hi) { return A; }
	static FRotator RInterpConstantTo(const FRotator& Current, const FRotator& Target, float DeltaTime, float Speed) { return Target; }
};

template <typename T>
struct TNumericLimits
{
	static constexpr T Max() { return std::numeric_limits<T>::max(); }
};

template <typename T>
class TArray
{
public:
	TArray() = default;
	TArray(std::initializer_list<T>) {}
	int32 Num() const { return 0; }
	bool IsEmpty() const { return true; }
	void Reset(int32 NewSize = 0) {}
	void Empty(int32 Slack = 0) {}
	/** Wie in Unreal: gibt den Index des neuen Elements zurück. */
	template <typename U> int32 Add(U&&) { return 0; }
	template <typename U> void AddUnique(U&&) {}
	template <typename... Args> int32 Emplace(Args&&... Values) { const T Item{ static_cast<Args&&>(Values)... }; return 0; }
	template <typename U> int32 Insert(U&&, int32 Index) { return Index; }
	template <typename U> int32 Remove(const U&) { return 0; }
	template <typename U> void Append(const U&) {}
	template <typename Predicate> const T* FindByPredicate(Predicate&& Pred) const { return Data && Pred(*Data) ? Data : nullptr; }
	template <typename Predicate> T* FindByPredicate(Predicate&& Pred) { return Data && Pred(*Data) ? Data : nullptr; }
	void SetNumUninitialized(int32) {}
	T& AddDefaulted_GetRef() { return *Data; }
	bool Contains(const T&) const { return false; }
	int32 Find(const T&) const { return -1; }
	template <typename Key> int32 IndexOfByKey(const Key& Wanted) const { return Data && *Data == Wanted ? 0 : -1; }
	template <typename Predicate> bool ContainsByPredicate(Predicate&& Pred) const { return Data && Pred(*Data); }
	template <typename Predicate> int32 IndexOfByPredicate(Predicate&& Pred) const { return Data && Pred(*Data) ? 0 : -1; }
	void RemoveAtSwap(int32 Index) {}
	void Append(std::initializer_list<T>) {}
	void Append(const T*, int32) {}
	void Swap(int32 A, int32 B) {}
	void Init(const T&, int32) {}
	void Reserve(int32) {}
	void SetNum(int32) {}
	void SetNumZeroed(int32) {}
	T* GetData() { return Data; }
	const T* GetData() const { return Data; }
	void Sort() {}
	bool operator==(const TArray&) const { return true; }
	bool operator!=(const TArray&) const { return false; }
	template <typename Predicate> void Sort(Predicate&&) {}
	template <typename Predicate> void StableSort(Predicate&&) {}
	template <typename Predicate> int32 RemoveAll(Predicate&& Pred) { return Data && Pred(*Data) ? 1 : 0; }
	void RemoveAt(int32 Index, int32 Count = 1) {}
	int32 HeapPush(const T&) { return 0; }
	void HeapPop(T&) {}
	bool IsValidIndex(int32) const { return true; }
	T& Last() { return *Data; }
	const T& Last() const { return *Data; }
	T& operator[](int32) { return *Data; }
	const T& operator[](int32) const { return *Data; }
	T* begin() { return Data; }
	T* end() { return Data; }
	const T* begin() const { return Data; }
	const T* end() const { return Data; }
private:
	T* Data = nullptr;
};

template <typename T>
class TSet
{
public:
	bool Contains(const T&) const { return false; }
	void Add(const T&, bool* bIsAlreadyInSetPtr = nullptr) {}
	void Remove(const T&) {}
	void Reset() {}
	int32 Num() const { return 0; }
	TArray<T> Array() const { return TArray<T>(); }
	const T* begin() const { return nullptr; }
	const T* end() const { return nullptr; }
};

template <typename K, typename V>
struct TPair
{
	K Key;
	V Value;
};

inline uint32 HashCombine(uint32 A, uint32 C) { return A ^ (C + 0x9e3779b9 + (A << 6) + (A >> 2)); }
inline uint32 GetTypeHash(const FName&) { return 0; }
inline uint32 GetTypeHash(int64 Value) { return static_cast<uint32>(Value); }

template <typename K, typename V>
class TMap
{
public:
	TMap() = default;
	TMap(std::initializer_list<TPair<K, V>>) {}
	V& Add(const K&, const V&) { return *Pairs()->ValuePtr(); }
	V& Add(const K&, V&&) { return *Pairs()->ValuePtr(); }
	V& FindOrAdd(const K&) { return *Pairs()->ValuePtr(); }
	V* Find(const K&) { return nullptr; }
	V& FindChecked(const K&) { return *Pairs()->ValuePtr(); }
	V FindRef(const K&) const { return V(); }
	const V* Find(const K&) const { return nullptr; }
	bool Contains(const K&) const { return false; }
	V& operator[](const K&) { return *Pairs()->ValuePtr(); }
	const V& operator[](const K&) const { return *Pairs()->ValuePtr(); }
	int32 GetKeys(TArray<K>& OutKeys) const { return 0; }
	int32 Remove(const K&) { return 0; }
	void Reset() {}
	int32 Num() const { return 0; }
	const TPair<K, V>* begin() const { return nullptr; }
	const TPair<K, V>* end() const { return nullptr; }
	TPair<K, V>* begin() { return nullptr; }
	TPair<K, V>* end() { return nullptr; }
	class TIterator
	{
	public:
		explicit operator bool() const { return false; }
		TIterator& operator++() { return *this; }
		const K& Key() const { return Item->Key; }
		V& Value() const { return Item->Value; }
		void RemoveCurrent() {}
	private:
		TPair<K, V>* Item = nullptr;
	};
	TIterator CreateIterator() { return TIterator(); }
private:
	struct FStorage { V* ValuePtr() const { return Item; } V* Item = nullptr; };
	const FStorage* Pairs() const { static const FStorage Storage; return &Storage; }
};

/** In Unreal aus Containers/ArrayView.h, das CoreMinimal mitbringt. */
template <typename T>
class TConstArrayView
{
public:
	TConstArrayView() : Data(nullptr), Count(0) {}
	TConstArrayView(const T* InData, int32 InCount) : Data(InData), Count(InCount) {}
	const T* begin() const { return Data; }
	const T* end() const { return Data + Count; }
	int32 Num() const { return Count; }
private:
	const T* Data;
	int32 Count;
};
template <typename T, size_t N>
TConstArrayView<T> MakeArrayView(const T (&Values)[N]) { return TConstArrayView<T>(Values, static_cast<int32>(N)); }

/** In Unreal aus Templates/Function.h, das CoreMinimal mitbringt. */
template <typename Signature>
using TFunction = std::function<Signature>;
template <typename Signature>
using TFunctionRef = std::function<Signature>;

/** Wie in Unreal: gemeinsamer Zeiger, TSharedRef ist nie leer. */
template <typename T>
class TSharedPtr
{
public:
	TSharedPtr() = default;
	TSharedPtr(std::nullptr_t) {}
	template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>> TSharedPtr(const TSharedPtr<U>& Other) : Ptr(Other.Get()) {}
	bool IsValid() const { return Ptr != nullptr; }
	explicit operator bool() const { return Ptr != nullptr; }
	T* Get() const { return Ptr; }
	T* operator->() const { return Ptr; }
	T& operator*() const { return *Ptr; }
	void Reset() { Ptr = nullptr; }
	auto ToSharedRef() const;
private:
	T* Ptr = nullptr;
};
template <typename T>
class TSharedRef
{
public:
	template <typename U, typename = std::enable_if_t<std::is_convertible_v<U*, T*>>> TSharedRef(const TSharedRef<U>&) {}
	TSharedRef() = default;
	T* operator->() const { return nullptr; }
	T& operator*() const { return *static_cast<T*>(nullptr); }
	template <typename U, typename = std::enable_if_t<std::is_convertible_v<T*, U*>>> operator TSharedPtr<U>() const { return TSharedPtr<U>(); }
};
template <typename T> auto TSharedPtr<T>::ToSharedRef() const { return TSharedRef<T>(); }
template <typename T, typename... Args>
TSharedRef<T> MakeShared(Args&&...) { return TSharedRef<T>(); }

template <typename T>
class TUniquePtr
{
public:
	TUniquePtr() = default;
	explicit TUniquePtr(T* In) : Ptr(In) {}
	TUniquePtr(TUniquePtr&&) = default;
	TUniquePtr(const TUniquePtr&) = delete;
	explicit operator bool() const { return Ptr != nullptr; }
	bool operator!() const { return Ptr == nullptr; }
	T* operator->() const { return Ptr; }
	T* Get() const { return Ptr; }
private:
	T* Ptr = nullptr;
};

template <typename T>
class TWeakObjectPtr
{
public:
	TWeakObjectPtr() = default;
	TWeakObjectPtr(T* In) : Ptr(In) {}
	bool IsValid() const { return Ptr != nullptr; }
	T* Get() const { return Ptr; }
	T& operator*() const { return *Get(); }
	T* operator->() const { return Ptr; }
	bool operator==(const TWeakObjectPtr& Other) const { return Ptr == Other.Ptr; }
	void Reset() { Ptr = nullptr; }
private:
	T* Ptr = nullptr;
};

template <typename T>
class TObjectPtr
{
public:
	TObjectPtr() = default;
	TObjectPtr(T* In) : Ptr(In) {}
	TObjectPtr& operator=(T* In) { Ptr = In; return *this; }
	operator T*() const { return Ptr; }
	T* operator->() const { return Ptr; }
	T* Get() const { return Ptr; }
	explicit operator bool() const { return Ptr != nullptr; }
private:
	T* Ptr = nullptr;
};

class UObject;

/**
 * Wie in Unreal: Cast zwischen Klassen ohne Verwandtschaft ergibt immer nullptr, UE 5.8 warnt dann. Hier ist es ein Fehler.
 * Ein Cast auf eine Schnittstelle (I…, kein UObject) prüft wie in Unreal zur Laufzeit.
 */
template <typename T, typename U> T* Cast(U* In)
{
	if constexpr (!std::is_base_of_v<UObject, std::remove_const_t<T>>)
	{
		return dynamic_cast<T*>(In);
	}
	else
	{
		static_assert(std::is_base_of_v<std::remove_const_t<U>, std::remove_const_t<T>> || std::is_base_of_v<std::remove_const_t<T>, std::remove_const_t<U>>, "Cast zwischen nicht verwandten Typen");
		return static_cast<T*>(static_cast<std::conditional_t<std::is_const_v<U>, const void*, void*>>(In));
	}
}

/** Unreal castet auch TObjectPtr direkt. */
template <typename T, typename U> T* Cast(const TObjectPtr<U>& In)
{
	return Cast<T>(In.Get());
}

class UWorld;
class UClass;
class UFunction;
class UPackage;

enum EObjectFlags : uint32 { RF_NoFlags = 0, RF_Public = 1, RF_Standalone = 2, RF_Transactional = 8, RF_Transient = 64 };
inline EObjectFlags operator|(EObjectFlags A, EObjectFlags B) { return static_cast<EObjectFlags>(static_cast<uint32>(A) | static_cast<uint32>(B)); }
inline EObjectFlags& operator|=(EObjectFlags& A, EObjectFlags B) { A = A | B; return A; }

struct FPropertyChangedEvent;

class UObject
{
public:
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent&) {}
#endif
	UClass* GetClass() const { return nullptr; }
	uint32_t GetUniqueID() const { return 0; }
	UFunction* FindFunction(FName) const { return nullptr; }
	virtual void ProcessEvent(UFunction*, void*) {}
	bool IsA(const UClass*) const { return true; }
	virtual ~UObject() = default;
	virtual void PostLoad() {}
	void ConditionalPostLoad() {}
	virtual UWorld* GetWorld() const { return nullptr; }
	FString GetName() const { return FString(); }
	FName GetFName() const { return FName(); }
	virtual void Serialize(class FArchive&) {}
	bool IsTemplate() const { return false; }
	UObject* GetOuter() const { return nullptr; }
	bool Modify(bool bAlwaysMarkDirty = true) { return true; }
	UPackage* GetPackage() const { return nullptr; }
	FString GetPathName() const { return FString(); }
	template <typename T> T* CreateDefaultSubobject(FName) { return nullptr; }
	template <typename T> bool IsA() const { return true; }
};

inline FString GetNameSafe(const UObject*) { return FString(); }
inline bool IsValid(const UObject* Object) { return Object != nullptr; }

/** In Unreal aus UObject/SoftObjectPath.h und UObject/SoftObjectPtr.h, die CoreMinimal bzw. die Engine-Header mitbringen. */
struct FSoftObjectPath
{
	FSoftObjectPath() = default;
	explicit FSoftObjectPath(const TCHAR*) {}
	FString GetLongPackageName() const { return FString(); }
	FString GetAssetName() const { return FString(); }
};

template <typename T>
class TSoftClassPtr
{
public:
	TSoftClassPtr() = default;
	explicit TSoftClassPtr(const FSoftObjectPath&) {}
	UClass* Get() const { return nullptr; }
};

template <typename T>
class TSoftObjectPtr
{
public:
	TSoftObjectPtr() = default;
	explicit TSoftObjectPtr(const FSoftObjectPath&) {}
	T* LoadSynchronous() const { return nullptr; }
	FSoftObjectPath ToSoftObjectPath() const { return FSoftObjectPath(); }
	FString ToString() const { return FString(); }
};

template <typename T> T* GetMutableDefault() { return nullptr; }
template <typename T> const T* GetDefault(const UClass*) { return nullptr; }
template <typename T> const T* GetDefault() { return nullptr; }

/** Nachbildung der dynamischen Multicast-Delegates inklusive Signaturprüfung bei AddDynamic. */
template <typename Arg>
class TBcsDynamicMulticast
{
public:
	template <typename UserClass, typename MemberOwner>
	void AddDynamic(UserClass* Object, void (MemberOwner::*Func)(Arg))
	{
		static_assert(std::is_base_of_v<MemberOwner, UserClass>, "Handler gehört nicht zur Klasse");
		(void)Object;
		(void)Func;
	}
	void Broadcast(Arg) const {}
};

#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(Name, ParamType, ParamName) \
	class Name : public TBcsDynamicMulticast<ParamType> {};

/** Wie TBcsDynamicMulticast, für keinen oder mehrere Parameter. */
template <typename... Args>
class TBcsDynamicMulticastN
{
public:
	template <typename UserClass, typename MemberOwner>
	void AddDynamic(UserClass* Object, void (MemberOwner::*Func)(Args...))
	{
		static_assert(std::is_base_of_v<MemberOwner, UserClass>, "Handler gehört nicht zur Klasse");
		(void)Object;
		(void)Func;
	}
	void Broadcast(Args...) const {}
};

#define DECLARE_DYNAMIC_MULTICAST_DELEGATE(Name) \
	class Name : public TBcsDynamicMulticastN<> {};
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(Name, Type1, Name1, Type2, Name2) \
	class Name : public TBcsDynamicMulticastN<Type1, Type2> {};
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(Name, Type1, Name1, Type2, Name2, Type3, Name3, Type4, Name4) \
	class Name : public TBcsDynamicMulticastN<Type1, Type2, Type3, Type4> {};
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(Name, Type1, Name1, Type2, Name2, Type3, Name3) \
	class Name : public TBcsDynamicMulticastN<Type1, Type2, Type3> {};

struct FTimerHandle {};

/** In Unreal aus Templates/UnrealTemplate.h, das CoreMinimal mitbringt. */
template <typename T>
std::remove_reference_t<T>&& MoveTemp(T&& Value) { return static_cast<std::remove_reference_t<T>&&>(Value); }

/** In Unreal aus Delegates/IDelegateInstance.h, das CoreMinimal mitbringt. */
class FDelegateHandle
{
public:
	bool IsValid() const { return false; }
	void Reset() {}
};

/** In Unreal aus HAL/UnrealMemory.h, das CoreMinimal mitbringt. */
struct FMemory
{
	static void Memzero(void*, size_t) {}
	static void* Memcpy(void* Dest, const void*, size_t) { return Dest; }
	static int32 Memcmp(const void*, const void*, size_t) { return 0; }
};
#define FMemory_Alloca(Size) (static_cast<void*>(nullptr))

#include "Templates/SubclassOf.h"
