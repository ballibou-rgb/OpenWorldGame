// Gerade genug Unreal, um Gelaende und Weltgenerator wirklich auszufuehren. Nur fuer Tools/landtest.
#pragma once
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cwctype>
#include <functional>
#include <limits>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
using int32 = int32_t; using uint32 = uint32_t; using int64 = int64_t; using uint64 = uint64_t; using uint8 = uint8_t; using int16 = int16_t; using TCHAR = wchar_t;
#define TEXT(X) L##X
#define OWGWORLD_API
#define OWGCORE_API
#define check(X) assert(X)
constexpr int32 INDEX_NONE = -1; constexpr int32 MAX_int32 = 2147483647;
template <class T> T&& MoveTemp(T& V) { return static_cast<T&&>(V); }
template <class T> struct TNumericLimits { static T Max() { return std::numeric_limits<T>::max(); } };
template <class F> using TFunctionRef = const std::function<F>&;
struct FMath
{
	static int32 FloorToInt32(double V) { return int32(std::floor(V)); }
	static int32 RoundToInt32(double V) { return int32(std::floor(V + 0.5)); }
	template <class T> static T Clamp(T V, T A, T B) { return V < A ? A : V > B ? B : V; }
	template <class T> static T Max(T A, T B) { return A > B ? A : B; }
	template <class T> static T Min(T A, T B) { return A < B ? A : B; }
	template <class T> static T Abs(T V) { return V < 0 ? -V : V; }
	static double Exp(double V) { return std::exp(V); }
	static double Cos(double V) { return std::cos(V); }
	static double Sqrt(double V) { return std::sqrt(V); }
	static double Asin(double V) { return std::asin(V); }
	static double Atan2(double Y, double X) { return std::atan2(Y, X); }
	static double FloorToDouble(double V) { return std::floor(V); }
	static double Sin(double V) { return std::sin(V); }
	static double Lerp(double A, double B, double T) { return A + (B - A) * T; }
};
struct FVector
{
	double X = 0, Y = 0, Z = 0;
	FVector() = default;
	FVector(double A, double B, double C) : X(A), Y(B), Z(C) {}
	FVector operator+(const FVector& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
	FVector operator-(const FVector& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
	FVector operator*(double S) const { return { X * S, Y * S, Z * S }; }
	FVector operator/(double S) const { return { X / S, Y / S, Z / S }; }
	double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
	FVector GetSafeNormal() const { const double L = Size(); return L > 1e-8 ? *this / L : FVector(); }
	static double Dist(const FVector& A, const FVector& B) { return (A - B).Size(); }
	static double DotProduct(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	static FVector CrossProduct(const FVector& A, const FVector& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
};
struct FVector2D { double X = 0, Y = 0; FVector2D() = default; FVector2D(double A, double B) : X(A), Y(B) {} };
struct FColor { uint8 B = 0, G = 0, R = 0, A = 255; FColor() = default; FColor(uint8 Red, uint8 Green, uint8 Blue, uint8 Alpha = 255) : B(Blue), G(Green), R(Red), A(Alpha) {} };
template <class F> void ParallelFor(int32 N, F Body) { for (int32 I = 0; I < N; ++I) Body(I); }
struct FIntVector { int32 X = 0, Y = 0, Z = 0; FIntVector(int32 A, int32 B, int32 C) : X(A), Y(B), Z(C) {} };
struct FIntPoint { int32 X = 0, Y = 0; FIntPoint(int32 A, int32 B) : X(A), Y(B) {} };
template <class T> struct TArray
{
	std::vector<T> V;
	TArray() = default;
	TArray(std::initializer_list<T> L) : V(L) {}
	int32 Num() const { return int32(V.size()); }
	auto& operator[](int32 I) { assert(I >= 0 && I < Num()); return V[size_t(I)]; }
	const auto& operator[](int32 I) const { assert(I >= 0 && I < Num()); return V[size_t(I)]; }
	int32 Add(const T& X) { V.push_back(X); return Num() - 1; }
	T& AddDefaulted_GetRef() { V.emplace_back(); return V.back(); }
	void Insert(const T& X, int32 I) { V.insert(V.begin() + I, X); }
	void Init(const T& X, int32 N) { V.assign(size_t(N), X); }
	void SetNumZeroed(int32 N) { V.resize(size_t(N), T()); }
	void SetNumUninitialized(int32 N) { V.resize(size_t(N)); }
	void Reset() { V.clear(); }
	bool IsEmpty() const { return V.empty(); }
	bool Contains(const T& X) const { return std::find(V.begin(), V.end(), X) != V.end(); }
	template <class F> bool ContainsByPredicate(F P) const { return std::any_of(V.begin(), V.end(), P); }
	template <class F> const T* FindByPredicate(F P) const { for (const T& X : V) if (P(X)) return &X; return nullptr; }
	bool operator!=(const TArray& O) const { return V != O.V; }
	auto begin() { return V.begin(); } auto end() { return V.end(); } auto begin() const { return V.begin(); } auto end() const { return V.end(); }
};
template <> struct TArray<bool> : TArray<char> {};
template <class T> struct TSet
{
	std::set<T> S;
	void Add(const T& X) { S.insert(X); } void Remove(const T& X) { S.erase(X); } bool Contains(const T& X) const { return S.count(X) > 0; } void Reset() { S.clear(); }
	auto begin() const { return S.begin(); } auto end() const { return S.end(); }
};
template <class K, class W> struct TMap
{
	std::map<K, W> M;
	const W* Find(const K& X) const { auto I = M.find(X); return I == M.end() ? nullptr : &I->second; }
	void Add(const K& X, const W& Y) { M[X] = Y; }
};
struct FString
{
	std::wstring S;
	FString() = default; FString(const TCHAR* T) : S(T) {}
	int32 Len() const { return int32(S.size()); }
	void AppendChar(TCHAR C) { S.push_back(C); }
	FString TrimStartAndEnd() const { return *this; }
	FString ToUpper() const { FString R; for (TCHAR C : S) R.S.push_back(TCHAR(std::towupper(wint_t(C)))); return R; }
	FString operator+(const TCHAR* T) const { FString R = *this; R.S += T; return R; }
	auto begin() const { return S.begin(); } auto end() const { return S.end(); }
};
struct FName { std::wstring S; FName() = default; FName(const TCHAR* T) : S(T) {} bool IsNone() const { return S.empty(); } bool operator==(const FName& O) const { return S == O.S; } };
struct FGuid { static FGuid NewGuid() { return {}; } FString ToString() const { static std::mt19937 R(7); FString X; for (int I = 0; I < 8; ++I) X.AppendChar(TCHAR(L'A' + R() % 26)); return X; } };
enum class EOWGBiomeLayout : uint8 { Region, Coast, Border, RiverSource, River };
struct FOWGBiomeRow { float Temperature = 0, Rainfall = 0, FogShare = 0, SandstormShare = 0; };
struct OWGSettings { static float Get(const TCHAR*) { return 1.f; } };
struct FOWGDig
{
	static constexpr double Step = 10.0;
	int16 X = 0, Y = 0, Z = 0; uint8 Radius = 0; bool bFill = false;
	FVector GetCenter() const { return FVector(X * Step, Y * Step, Z * Step); }
	double GetRadius() const { return Radius * Step; }
};
