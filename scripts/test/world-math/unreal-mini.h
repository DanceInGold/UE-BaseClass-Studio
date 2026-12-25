// Kleine, echte Nachbildung der Unreal-Typen, die BcsWorldMath benutzt. Anders als tests/cpp-stubs rechnet sie wirklich.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

typedef int32_t int32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;
typedef char TCHAR;
#define TEXT(x) x

struct FVector
{
	static const FVector ZeroVector;
	double X, Y, Z;
	FVector() : X(0.0), Y(0.0), Z(0.0) {}
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	FVector operator+(const FVector& V) const { return FVector(X + V.X, Y + V.Y, Z + V.Z); }
	FVector operator-(const FVector& V) const { return FVector(X - V.X, Y - V.Y, Z - V.Z); }
	FVector operator*(double Scale) const { return FVector(X * Scale, Y * Scale, Z * Scale); }
};
inline const FVector FVector::ZeroVector;
struct FVector2D
{
	double X, Y;
	FVector2D() : X(0.0), Y(0.0) {}
	FVector2D(double InX, double InY) : X(InX), Y(InY) {}
};
struct FVector2f
{
	float X, Y;
	FVector2f() : X(0.f), Y(0.f) {}
	FVector2f(float InX, float InY) : X(InX), Y(InY) {}
};
struct FLinearColor
{
	float R, G, B, A;
	FLinearColor() : R(0.f), G(0.f), B(0.f), A(1.f) {}
	FLinearColor(float InR, float InG, float InB, float InA = 1.f) : R(InR), G(InG), B(InB), A(InA) {}
};

template <typename T>
class TSharedPtr
{
public:
	TSharedPtr() = default;
	explicit TSharedPtr(std::shared_ptr<T> InHeld) : Held(std::move(InHeld)) {}
	bool IsValid() const { return Held != nullptr; }
	T* Get() const { return Held.get(); }
	T& operator*() const { return *Held; }
	T* operator->() const { return Held.get(); }
private:
	std::shared_ptr<T> Held;
};

template <typename T>
class TArray
{
public:
	int32 Num() const { return static_cast<int32>(Items.size()); }
	void Reset(int32 = 0) { Items.clear(); }
	int32 Add(const T& Item) { Items.push_back(Item); return Num() - 1; }
	void SetNum(int32 Count) { Items.resize(Count); }
	void SetNumZeroed(int32 Count) { Items.resize(Count); }
	void RemoveAt(int32 Index) { Items.erase(Items.begin() + Index); }
	/** Das Kleinste kommt zuerst heraus, wie in Unreal. */
	void HeapPush(const T& Item) { Items.push_back(Item); std::push_heap(Items.begin(), Items.end(), Later); }
	void HeapPop(T& Out) { std::pop_heap(Items.begin(), Items.end(), Later); Out = Items.back(); Items.pop_back(); }
	void SetNumUninitialized(int32 Count) { Items.resize(Count); }
	T* GetData() { return Items.data(); }
	const T* GetData() const { return Items.data(); }
	T& operator[](int32 Index) { return Items.at(Index); }
	const T& operator[](int32 Index) const { return Items.at(Index); }
	auto begin() { return Items.begin(); }
	auto end() { return Items.end(); }
	auto begin() const { return Items.begin(); }
	auto end() const { return Items.end(); }
private:
	static bool Later(const T& A, const T& B) requires requires { A < B; } { return B < A; }
	std::vector<T> Items;
};

class FString
{
public:
	template <typename... Args>
	static FString Printf(const char* Format, Args... Values)
	{
		char Buffer[256];
		std::snprintf(Buffer, sizeof(Buffer), Format, Values...);
		FString Result;
		Result.Text = Buffer;
		return Result;
	}
	const char* operator*() const { return Text.c_str(); }
private:
	std::string Text;
};

struct FMath
{
	static double Loge(double A) { return std::log(A); }
	static double Exp(double A) { return std::exp(A); }
	static double Tan(double A) { return std::tan(A); }
	static double Atan(double A) { return std::atan(A); }
	static double Atan2(double Y, double X) { return std::atan2(Y, X); }
	static double Sqrt(double A) { return std::sqrt(A); }
	static double Cos(double A) { return std::cos(A); }
	static double Sin(double A) { return std::sin(A); }
	static double Abs(double A) { return std::fabs(A); }
	static int32 RandRange(int32 Low, int32 High) { return Low + std::rand() % (High - Low + 1); }
	static double RoundToDouble(double A) { return std::floor(A + 0.5); }
	static double FloorToDouble(double A) { return std::floor(A); }
	template <typename T> static T Min(T A, T B) { return A < B ? A : B; }
	template <typename T> static T Max(T A, T B) { return A > B ? A : B; }
	template <typename T> static T Clamp(T V, T Lo, T Hi) { return V < Lo ? Lo : (V > Hi ? Hi : V); }
};

struct FMemory
{
	static void Memcpy(void* To, const void* From, size_t Size) { std::memcpy(To, From, Size); }
	static int32 Memcmp(const void* A, const void* B, size_t Size) { return std::memcmp(A, B, Size); }
};
