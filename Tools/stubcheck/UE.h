#pragma once
#include <cstdint>
#include <type_traits>
#include <initializer_list>
#include <utility>
#include <new>
#include <functional>
typedef int16_t int16; typedef uint64_t uint64; typedef int32_t int32;
#define MAX_int32 INT32_MAX
#define INDEX_NONE -1
#define MAX_int64 ((int64)0x7fffffffffffffffLL)
 typedef int64_t int64; typedef uint8_t uint8; typedef uint32_t uint32; typedef char16_t TCHAR; typedef char ANSICHAR;
#define TEXT(x) u##x
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define SLATE_X
#define OWGCORE_API
#define OWGDATA_API
#define OWGPERSISTENCE_API
#define OWGSURVIVAL_API
#define OWGWORLD_API
#define OPENWORLDGAME_API
#define IMPLEMENT_MODULE(a,b)
#define IMPLEMENT_PRIMARY_GAME_MODULE(a,b,c)
#define UE_ARRAY_COUNT(a) (sizeof(a)/sizeof(a[0]))
struct FLogCat{}; enum ELogV{Log,All,Display,Error,Warning};
#define DECLARE_LOG_CATEGORY_EXTERN(n,a,b) extern FLogCat n
#define DEFINE_LOG_CATEGORY(n) FLogCat n
inline void LogPrintf(const FLogCat&,const TCHAR*,...){}
#define UE_LOG(c,v,...) do{ (void)ELogV::v; LogPrintf(c,__VA_ARGS__);}while(0)
template<class T> std::remove_reference_t<T>&& MoveTemp(T&& t){return static_cast<std::remove_reference_t<T>&&>(t);}
namespace ESearchCase{enum Type{IgnoreCase};}
struct FName; struct FStringView{};
template<class T> struct TArray{ int32 AddUnique(const T&); int32 Find(const T&)const; template<class P> void Sort(P){} int32 Num()const{return 0;} bool IsEmpty()const; bool IsValidIndex(int32)const; T& operator[](int32){return *(T*)0;} const T& operator[](int32)const{return *(T*)0;} T& AddDefaulted_GetRef(){return *(T*)0;} int32 Add(const T&){return 0;} void Insert(const T&,int32); void Init(const T&,int32); T& Add_GetRef(const T&); void Append(const TArray&); void Reset(); void SetNum(int32); void SetNumZeroed(int32); T* GetData(); const T* GetData()const; template<class P> int32 IndexOfByPredicate(P)const{return 0;} T* begin(){return 0;} T* end(){return 0;} TArray(); TArray(std::initializer_list<T>); bool Contains(const T&)const; bool operator!=(const TArray&)const; void SetNumUninitialized(int32); int32 AddDefaulted(int32=1); void RemoveAt(int32,int32=1); void RemoveAtSwap(int32); int32 Remove(const T&); template<class P> T* FindByPredicate(P){return 0;} template<class P> const T* FindByPredicate(P)const{return 0;} template<class P> bool ContainsByPredicate(P)const{return false;} template<class P> int32 RemoveAll(P){return 0;} const T* begin()const{return 0;} const T* end()const{return 0;} };
struct FString{ FString(); FString(const TCHAR*); explicit FString(const char*); bool StartsWith(const TCHAR*)const; bool Split(const FString&,FString*,FString*)const; template<class...A> static FString Printf(const TCHAR* f,const A&...){ static_assert((std::is_trivially_copyable_v<A>&&...)); return {};} const TCHAR* operator*()const; bool IsEmpty()const; void AppendChar(TCHAR); FString ToUpper()const; int32 Len()const; bool Equals(const FString&,ESearchCase::Type)const; FString TrimStartAndEnd()const; FString Left(int32)const; FString Mid(int32)const; FString TrimStart()const; FString TrimEnd()const; int32 Find(const FString&)const; TCHAR operator[](int32)const; FString Replace(const TCHAR*,const TCHAR*)const; template<class A> int32 ParseIntoArrayLines(A&)const; void Reset(); FString& operator+=(const FString&); const TCHAR* begin()const;const TCHAR*end()const; };
FString operator/(const FString&,const TCHAR*);FString operator/(const FString&,const FString&);FString operator+(const FString&,const TCHAR*); bool operator==(const FString&,const FString&); FString operator+(const TCHAR*,const FString&); FString operator+(const FString&,const FString&);
struct FName{ FName(); FName(const TCHAR*); FString ToString()const; bool operator==(const FName&)const; bool operator==(const TCHAR*)const; bool IsNone()const; };
struct FCString{static int32 Strlen(const TCHAR*);static int32 Atoi(const TCHAR*);static float Atof(const TCHAR*);}; struct FText{ bool IsEmpty()const; static FText FromString(const FString&); static FText GetEmpty(); FString ToString()const; };
template<class K,class V> struct TPair{K Key;V Value;}; template<class T> struct TSet{int32 Num()const;int32 Remove(const T&);bool IsEmpty()const;void Reset();TSet();const T*begin()const;const T*end()const;void Add(const T&);TSet(std::initializer_list<T>);bool Contains(const T&)const;}; template<class K,class V> struct TMap{ void Reset(); int32 Num()const; V& FindOrAdd(const K&); TMap(); TMap(std::initializer_list<TPair<K,V>>); bool IsEmpty()const; const V* Find(const K&)const; int32 Remove(const K&); V FindRef(const K&)const; bool Contains(const K&)const; TPair<K,V>*begin();TPair<K,V>*end();const TPair<K,V>*begin()const;const TPair<K,V>*end()const;  V& Add(const K&,const V&); V* Find(const K&); };
template<class T> struct TOptional{ TOptional& operator=(T&&); bool IsSet()const; T& GetValue(); const T& GetValue()const; T* operator->(); const T* operator->()const; void Reset(); };
template<class T> struct TNumericLimits{ static T Max(); };
template<class T> struct TFunctionRef; template<class R,class...A> struct TFunctionRef<R(A...)>{ template<class F,class=std::enable_if_t<std::is_invocable_r_v<R,F,A...>>> TFunctionRef(F&&){} R operator()(A...)const; };
enum class EGuidFormats{DigitsWithHyphens};
struct FGuid{ bool IsValid()const; bool operator==(const FGuid&)const; static FGuid NewGuid(); FString ToString(EGuidFormats=EGuidFormats::DigitsWithHyphens)const; static bool Parse(const FString&,FGuid&); };
struct FRotator; struct FVector2D{double X,Y;FVector2D();FVector2D(double,double);FVector2D operator*(double)const;}; struct FVector2f{float X,Y;FVector2f();FVector2f(float,float);explicit FVector2f(const FVector2D&);};
struct FVector{ FVector operator/(double)const; double X,Y,Z; FVector(){} FVector(double,double,double); static const FVector ZeroVector; FVector operator*(double)const; FVector operator+(const FVector&)const; FVector operator-(const FVector&)const; double Size2D()const; bool ContainsNaN()const; bool operator==(const FVector&)const; double Size()const; bool IsNearlyZero()const; FRotator Rotation()const; static double Dist(const FVector&,const FVector&);static double Dist2D(const FVector&,const FVector&); FVector GetSafeNormal2D()const; FVector GetSafeNormal()const; static FVector CrossProduct(const FVector&,const FVector&); static double DotProduct(const FVector&,const FVector&); };
struct FIntVector{ int32 X,Y,Z; FIntVector(); FIntVector(int32,int32,int32); };
struct FRotator{ FRotator operator*(double)const; FRotator operator+(const FRotator&)const; double Pitch,Yaw,Roll; FRotator(double,double,double); static const FRotator ZeroRotator; FVector Vector()const; FVector RotateVector(const FVector&)const; FRotator(); struct FQuat Quaternion()const; };
struct FQuat{static const FQuat Identity;};
namespace EAxis{enum Type{X,Y,Z};}
struct FRotationMatrix{ FRotationMatrix(const FRotator&); FVector GetUnitAxis(EAxis::Type)const; };
struct FTransform{ FVector InverseTransformPosition(const FVector&)const; FVector TransformPosition(const FVector&)const; FTransform(); explicit FTransform(const FVector&); FTransform(const FRotator&,const FVector&); FVector GetLocation()const; };
struct FColor{ static FColor FromHex(const FString&); };
struct FLinearColor{ float A; FLinearColor operator*(float)const; static const FLinearColor White; FLinearColor(float,float,float,float=1); FLinearColor(const FColor&); };
#define check(x) ((void)(x))
struct FMath{static double FloorToDouble(double); static double FInterpTo(double,double,double,double); static double Abs(double);static double Exp(double);static double Pow(double,double);static double Sqrt(double);static float Max3(float,float,float);static double Cos(double);static double Sin(double);static double DegreesToRadians(double); template<class T> static T Clamp(T,T,T); static double Frac(double); static float SmoothStep(float,float,float); template<class T> static T Lerp(const T&,const T&,float); static int32 FloorToInt32(double);static int32 RoundToInt32(double);static int32 CeilToInt32(double);static double Fmod(double,double);static double FRandRange(double,double);static float FRand();static bool RandBool(); static int32 RandRange(int32,int32);static int64 RandRange(int64,int64);static double GridSnap(double,double); template<class T> static T Max(T a,T b); template<class T> static T Min(T,T); static int32 RoundToInt(float); static float RoundToFloat(float); };
struct FRandomStream{ FRandomStream(int32); float FRandRange(float,float); };
struct FCrc{ static uint32 StrCrc32(const TCHAR*); };
struct FChar{ static bool IsAlnum(TCHAR); };
struct FTCHARToUTF8{ FTCHARToUTF8(const TCHAR*); const ANSICHAR* Get()const; int32 Length()const; };
struct FSHAHash{FString ToString()const;}; struct FSHA1{ static FSHAHash HashBuffer(const void*,uint64_t); };
struct FDateTime{ static FDateTime UtcNow(); static FDateTime Now(); static FDateTime FromUnixTimestamp(int64); FString ToString(const TCHAR*)const; int64 ToUnixTimestamp()const; };
struct FPlatformTime{static double Seconds();}; struct FPlatformProperties{static const char* IniPlatformName();}; struct FPlatformMisc{static FString GetEnvironmentVariable(const TCHAR*);static FString GetPrimaryGPUBrand();static void RequestExitWithStatus(bool,uint8);};
struct FCommandLine{static const TCHAR* Get();};
struct FParse{ static bool Param(const TCHAR*,const TCHAR*); static bool Value(const TCHAR*,const TCHAR*,FString&);static bool Value(const TCHAR*,const TCHAR*,int32&);static bool Value(const TCHAR*,const TCHAR*,float&); };
struct FPaths{ static bool FileExists(const FString&); static FString ProjectSavedDir();static FString ProjectContentDir();static FString GetPath(const FString&);static FString MakeValidFileName(const FString&);static FString ConvertRelativePathToFull(const FString&); };
struct FFileHelper{ static bool LoadFileToString(FString&,const TCHAR*); enum class EEncodingOptions{AutoDetect,ForceUTF8WithoutBOM}; static bool SaveStringToFile(const FString&,const TCHAR*,EEncodingOptions=EEncodingOptions::AutoDetect); };
struct IFileManager{static IFileManager& Get(); bool FileExists(const TCHAR*)const; bool MakeDirectory(const TCHAR*,bool);};
// UObject
struct UClass{}; struct UScriptStruct{};
struct FDataValidationContext; struct UObject{ void AddToRoot(); virtual int IsDataValid(FDataValidationContext&)const{return 0;} virtual ~UObject(){} void SaveConfig(); void GetLifetimeDummy(); };
template<class T> struct TObjectPtr{ TObjectPtr(); TObjectPtr(T*); template<class U,class=std::enable_if_t<std::is_convertible_v<U*,T*>>> TObjectPtr(const TObjectPtr<U>&); operator T*()const; T* operator->()const; T& operator*()const; };
template<class T> struct TWeakObjectPtr{ TWeakObjectPtr(); TWeakObjectPtr(T*); bool IsValid()const; T* operator->()const; T* Get()const; };
template<class T> T* NewObject(UObject*); template<class T> T* NewObject(UObject*,FName); template<class T> T* LoadObject(UObject*,const TCHAR*,const TCHAR* =0,unsigned=0); enum{LOAD_NoWarn=1,LOAD_Quiet=2}; template<class T,class U> T* Cast(U*); template<class T,class U> T* CastChecked(U*);
template<class T,class U> T* Cast(const TObjectPtr<U>&);
template<class T> T* GetMutableDefault(); template<class T> const T* GetDefault(); bool IsValid(const UObject*); FString GetNameSafe(const UObject*);
template<class...A> struct TMulticast{ void Broadcast(A...); template<class U> void AddUObject(U*,void(U::*)(A...)); void RemoveAll(const void*); };
#define DECLARE_MULTICAST_DELEGATE_ThreeParams(n,a,b,c) typedef TMulticast<a,b,c> n
#define DECLARE_MULTICAST_DELEGATE_OneParam(n,a) typedef TMulticast<a> n
#define DECLARE_MULTICAST_DELEGATE_TwoParams(n,a,b) typedef TMulticast<a,b> n;
typedef TMulticast<> FSimpleMulticastDelegate;
struct FLifetimeProperty{}; enum{COND_OwnerOnly};
#define DOREPLIFETIME(c,v) (void)sizeof(((c*)0)->v)
#define DOREPLIFETIME_CONDITION(c,v,x) (void)sizeof(((c*)0)->v)
struct FTableRowBase{};
struct UDataTable:UObject{ TObjectPtr<UScriptStruct> RowStruct; TArray<FString> CreateTableFromJSONString(const FString&); template<class T> T* FindRow(FName,const TCHAR*,bool)const; TArray<FName> GetRowNames()const; template<class T> void ForeachRow(const TCHAR*,TFunctionRef<void(const FName&,const T&)>)const; };
struct FSubsystemCollectionBase{}; struct USubsystem:UObject{virtual void Initialize(FSubsystemCollectionBase&){}virtual void Deinitialize(){}}; struct UEngineSubsystem:USubsystem{};
enum ENetMode{NM_Standalone,NM_DedicatedServer,NM_ListenServer,NM_Client}; enum ENetDormancy{DORM_Awake,DORM_DormantAll};
enum ECollisionResponse{ECR_Ignore,ECR_Block}; enum ECollisionChannel{ECC_WorldDynamic,ECC_WorldStatic,ECC_Pawn}; namespace ECollisionEnabled{enum Type{NoCollision,QueryAndPhysics};} namespace EComponentMobility{enum Type{Movable};}
enum class ESpawnActorCollisionHandlingMethod{AlwaysSpawn,AdjustIfPossibleButAlwaysSpawn}; namespace EEndPlayReason{enum Type{Quit};}
struct UActorComponent:UObject{ void RegisterComponent(); void DestroyComponent(); void SetComponentTickEnabled(bool); void SetIsReplicatedByDefault(bool); virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>&)const{} };
struct USceneComponent:UActorComponent{ FRotator GetComponentRotation()const; FVector GetComponentScale()const; FVector GetComponentLocation()const; void SetUsingAbsoluteLocation(bool);void SetUsingAbsoluteRotation(bool);void SetUsingAbsoluteScale(bool);void SetWorldLocationAndRotation(FVector,FRotator);void SetWorldScale3D(FVector); void SetupAttachment(USceneComponent*,FName=FName()); void SetRelativeLocation(FVector);void SetRelativeRotation(FRotator);void SetRelativeScale3D(FVector);void SetVisibility(bool,bool=false);void SetMobility(EComponentMobility::Type); };
bool IsRunningDedicatedServer(); struct UMaterialInterface:UObject{FString GetName()const;}; struct UMaterialInstanceDynamic:UMaterialInterface{ TObjectPtr<UMaterialInterface> Parent;static UMaterialInstanceDynamic* Create(UMaterialInterface*,UObject*);void SetVectorParameterValue(FName,FLinearColor);}; struct UStaticMesh:UObject{};
struct AActor; struct FHitResult; struct UPrimitiveComponent; struct FHitDelegate{ template<class U> void AddDynamic(U*,void(U::*)(UPrimitiveComponent*,AActor*,UPrimitiveComponent*,FVector,const FHitResult&)); };
struct UPrimitiveComponent:USceneComponent{ UMaterialInterface* GetMaterial(int32)const; FHitDelegate OnComponentHit; void IgnoreActorWhenMoving(AActor*,bool); void SetMaterial(int32,UMaterialInterface*); void SetCollisionProfileName(FName); void SetCollisionEnabled(ECollisionEnabled::Type); void SetCollisionObjectType(ECollisionChannel); void SetCollisionResponseToAllChannels(ECollisionResponse); void SetCollisionResponseToChannel(ECollisionChannel,ECollisionResponse); UMaterialInstanceDynamic* CreateAndSetMaterialInstanceDynamic(int32); UMaterialInstanceDynamic* CreateDynamicMaterialInstance(int32); void SetCastShadow(bool); };
struct UStaticMeshComponent:UPrimitiveComponent{ UStaticMesh* GetStaticMesh()const; bool SetStaticMesh(UStaticMesh*); }; struct UBoxComponent:UPrimitiveComponent{void SetBoxExtent(FVector);}; struct UCapsuleComponent:UPrimitiveComponent{float GetScaledCapsuleHalfHeight()const;void InitCapsuleSize(float,float);void SetCapsuleSize(float,float);};
struct USphereComponent:UPrimitiveComponent{ void InitSphereRadius(float); };
struct FProcMeshTangent{}; struct UProceduralMeshComponent:UPrimitiveComponent{ void ClearAllMeshSections(); void SetNetAddressable(); void CreateMeshSection(int32,const TArray<FVector>&,const TArray<int32>&,const TArray<FVector>&,const TArray<FVector2D>&,const TArray<FColor>&,const TArray<FProcMeshTangent>&,bool); void ClearMeshSection(int32); };
struct UProjectileMovementComponent:UActorComponent{ FVector Velocity; float ProjectileGravityScale; bool bRotationFollowsVelocity; };
struct UExponentialHeightFogComponent:USceneComponent{void SetFogDensity(float);}; struct UDirectionalLightComponent:USceneComponent{void SetIntensity(float);void SetLightColor(FLinearColor);int32 AtmosphereSunLightIndex;bool bAtmosphereSunLight;}; struct USkyAtmosphereComponent:USceneComponent{}; struct USkyLightComponent:USceneComponent{bool bRealTimeCapture;};
struct UPointLightComponent:USceneComponent{void SetLightColor(FLinearColor);void SetAttenuationRadius(float);}; struct USpringArmComponent:USceneComponent{static const FName SocketName;float TargetArmLength;bool bUsePawnControlRotation;}; struct UCameraComponent:USceneComponent{};
struct UInputComponent:UActorComponent{};
struct FTimerHandle{}; struct FTimerDelegate{ template<class U,class...P,class...A> static FTimerDelegate CreateUObject(U*,void(U::*)(P...),A...); };
struct FTimerManager{void ClearTimer(FTimerHandle&); template<class U> void SetTimer(FTimerHandle&,U*,void(U::*)(),float,bool); void SetTimer(FTimerHandle&,const FTimerDelegate&,float,bool); };
struct AController; struct APawn; struct FDamageEvent{}; enum class EAutoPossessAI{Disabled}; struct UWorld; struct AActor:UObject{ FVector GetVelocity()const; float InitialLifeSpan; void SetReplicateMovement(bool); AActor* Owner; APawn* Instigator; TArray<FName> Tags; virtual bool IsNetRelevantFor(const AActor*,const AActor*,const FVector&)const{return true;} const FTransform& GetActorTransform()const; bool IsActorBeingDestroyed()const; void SetLifeSpan(float); virtual float TakeDamage(float,const FDamageEvent&,AController*,AActor*); bool HasAuthority()const; AActor* GetOwner()const; bool Destroy(); void AddActorWorldOffset(FVector); bool TeleportTo(const FVector&,const FRotator&,bool=false,bool=false); bool bReplicates,bAlwaysRelevant; ENetDormancy NetDormancy; struct{bool bCanEverTick,bStartWithTickEnabled;}PrimaryActorTick; TObjectPtr<USceneComponent> RootComponent; ESpawnActorCollisionHandlingMethod SpawnCollisionHandlingMethod; template<class T> T* CreateDefaultSubobject(FName); virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>&)const{} virtual void Tick(float){} virtual void BeginPlay(){} virtual void EndPlay(const EEndPlayReason::Type){} UWorld* GetWorld()const; ENetMode GetNetMode()const; bool HasActorBegunPlay()const; void SetActorEnableCollision(bool);void SetActorTickEnabled(bool);void FlushNetDormancy();void ForceNetUpdate();void SetNetUpdateFrequency(float);void FinishSpawning(const FTransform&);FVector GetActorLocation()const;FVector GetActorForwardVector()const;FVector GetActorRightVector()const;FRotator GetActorRotation()const;FTimerManager& GetWorldTimerManager()const; template<class T> T* FindComponentByClass()const; };
struct APawn; extern uint64 GFrameCounter; struct APlayerState:AActor{ float GetPingInMilliseconds()const;}; struct AController:AActor{ TObjectPtr<APlayerState> PlayerState; template<class T>T* GetPlayerState()const; APawn* GetPawn()const; template<class T> T* GetPawn()const; };
struct APawn:AActor{ bool IsLocallyControlled()const; bool bUseControllerRotationYaw; AController* GetController()const; template<class T>T* GetController()const; FRotator GetControlRotation()const; void AddMovementInput(FVector,float=1); EAutoPossessAI AutoPossessAI; void AddControllerYawInput(float); void AddControllerPitchInput(float); virtual void SetupPlayerInputComponent(UInputComponent*){} };
struct UCharacterMovementComponent:UActorComponent{struct FNav{bool bCanCrouch;}; FNav& GetNavAgentPropertiesRef(); void SetCrouchedHalfHeight(float); bool IsCrouching()const; bool IsMovingOnGround()const; float MaxWalkSpeedCrouched; bool bRunPhysicsWithNoController,bOrientRotationToMovement;FRotator RotationRate{0,0,0};float MaxWalkSpeed,JumpZVelocity;};
struct ACharacter:APawn{ FVector GetLastMovementInputVector()const; virtual void LaunchCharacter(FVector,bool,bool); UCapsuleComponent* GetCapsuleComponent()const; UCharacterMovementComponent* GetCharacterMovement()const; virtual void Jump(); virtual void StopJumping(); virtual void Crouch(bool=false); virtual void UnCrouch(bool=false); };
struct ULocalPlayer; enum ETravelType{TRAVEL_Absolute}; struct FInputModeDataBase{}; struct FInputModeUIOnly:FInputModeDataBase{template<class T> void SetWidgetToFocus(const T&){}}; struct FInputModeGameOnly:FInputModeDataBase{};
struct APlayerCameraManager:AActor{FVector GetCameraLocation()const;void SetFOV(float);}; struct FApp{static void SetVolumeMultiplier(float); static double GetDeltaTime();};
struct APlayerController:AController{ TObjectPtr<APlayerCameraManager> PlayerCameraManager; ULocalPlayer* GetLocalPlayer()const; virtual void AcknowledgePossession(APawn*){} virtual void PawnLeavingGame(){} bool IsLocalController()const; void ClientTravel(const FString&,ETravelType); void SetShowMouseCursor(bool); virtual FString ConsoleCommand(const FString&,bool bWriteToLog=true); void GetPlayerViewPoint(FVector&,FRotator&)const; void SetInputMode(const FInputModeDataBase&); };
typedef TWeakObjectPtr<APlayerController>* FConstPlayerControllerIterator_; struct FConstPlayerControllerIterator{explicit operator bool()const;void operator++();TWeakObjectPtr<APlayerController>& operator*()const;TWeakObjectPtr<APlayerController>* operator->()const;}; struct AGameStateBase:AActor{double GetServerWorldTimeSeconds()const;TArray<TObjectPtr<APlayerState>> PlayerArray;}; struct AGameSession:AActor{int32 MaxPlayers;};
struct AGameModeBase:AActor{ TObjectPtr<AGameSession> GameSession; UClass*DefaultPawnClass,*PlayerControllerClass,*GameStateClass,*PlayerStateClass; template<class T>T* GetGameState()const; virtual void InitGame(const FString&,const FString&,FString&){} virtual void StartPlay(){} virtual void PostLogin(APlayerController*){} virtual void Logout(AController*){} virtual void HandleStartingNewPlayer_Implementation(APlayerController*){} virtual bool PlayerCanRestart_Implementation(APlayerController*){return true;} virtual APawn* SpawnDefaultPawnFor_Implementation(AController*,AActor*){return 0;} APawn* SpawnDefaultPawnAtTransform(AController*,const FTransform&); void RestartPlayer(AController*); int32 GetNumPlayers(); };
struct FCollisionQueryParams{void AddIgnoredActor(const AActor*);}; struct FOverlapResult{AActor* GetActor()const;}; struct FCollisionObjectQueryParams{FCollisionObjectQueryParams(ECollisionChannel);void AddObjectTypesToQuery(ECollisionChannel);}; struct FCollisionShape{static FCollisionShape MakeSphere(float);static FCollisionShape MakeBox(const FVector&);}; struct FHitResult{AActor* GetActor()const;FVector ImpactPoint,ImpactNormal;};
struct UWorld:UObject{ ENetMode GetNetMode()const; template<class T> T* SpawnActor(const FVector&,const FRotator&); APlayerController* GetFirstPlayerController()const; bool bIsTearingDown; template<class T=AGameStateBase>T* GetGameState()const; FConstPlayerControllerIterator GetPlayerControllerIterator()const; bool LineTraceSingleByObjectType(FHitResult&,const FVector&,const FVector&,const FCollisionObjectQueryParams&,const FCollisionQueryParams& ={})const; bool OverlapAnyTestByObjectType(const FVector&,const FQuat&,const FCollisionObjectQueryParams&,const FCollisionShape&,const FCollisionQueryParams& ={})const; template<class T>T* GetAuthGameMode()const; template<class T>T* SpawnActor(); template<class T>T* SpawnActorDeferred(UClass*,const FTransform&,AActor*,APawn*,ESpawnActorCollisionHandlingMethod); double GetTimeSeconds()const; bool OverlapMultiByObjectType(TArray<FOverlapResult>&,const FVector&,const FQuat&,const FCollisionObjectQueryParams&,const FCollisionShape&,const FCollisionQueryParams&)const; };
template<class T> struct TActorIterator{ TActorIterator(const UWorld*); explicit operator bool()const; void operator++(); T* operator*()const; T* operator->()const; };
namespace ConstructorHelpers{template<class T> struct FObjectFinder{T* Object; FObjectFinder(const TCHAR*);};}
// Input
struct FKey{bool IsValid()const; bool operator==(const FKey&)const; bool operator!=(const FKey&)const;}; struct EKeys{static const FKey W,A,S,D,E,P,V,Enter,Mouse2D,SpaceBar,F10,Q,One,Two,Three,Four,Five,Six,Seven,Eight,Nine,Zero,Escape,LeftMouseButton,MouseScrollDown,MouseScrollUp,F,X,Tab,C,R,RightMouseButton,LeftShift,MiddleMouseButton,G,LeftControl,M,J,I,B,LeftAlt;};
enum class EInputActionValueType{Boolean,Axis1D,Axis2D}; struct UInputAction:UObject{EInputActionValueType ValueType;}; struct FInputActionValue{template<class T>T Get()const;};
struct UInputModifier:UObject{}; struct UInputModifierNegate:UInputModifier{}; struct UInputModifierScalar:UInputModifier{FVector Scalar;}; struct UInputModifierSwizzleAxis:UInputModifier{}; struct FEnhancedActionKeyMapping{TArray<TObjectPtr<UInputModifier>> Modifiers;};
struct UInputMappingContext:UObject{FEnhancedActionKeyMapping& MapKey(const UInputAction*,FKey);}; enum class ETriggerEvent{Triggered,Started,Completed};
struct UEnhancedInputComponent:UInputComponent{ template<class U,class V> void BindAction(const UInputAction*,ETriggerEvent,U*,void(V::*)()); template<class U,class V> void BindAction(const UInputAction*,ETriggerEvent,U*,void(V::*)(const FInputActionValue&)); };
struct UEnhancedInputLocalPlayerSubsystem:USubsystem{void AddMappingContext(const UInputMappingContext*,int32);};
// Slate
enum class ESPMode{NotThreadSafe,ThreadSafe}; template<class T,ESPMode=ESPMode::ThreadSafe> struct TSharedPtr; template<class T,ESPMode=ESPMode::ThreadSafe> struct TSharedRef; struct SWidget{FName GetType()const; void ForceVolatile(bool); TSharedRef<SWidget,ESPMode::ThreadSafe> AsShared();}; template<class T> struct TWeakPtr{ TWeakPtr(const TSharedRef<T>&); bool IsValid()const; TSharedPtr<T> Pin()const; }; template<class T,ESPMode> struct TSharedRef{ template<class U,class=std::enable_if_t<std::is_convertible_v<U*,T*>>> TSharedRef(const TSharedRef<U>&); TSharedRef(const TSharedRef&); T* operator->()const; };
template<class T,class...A> TSharedRef<T> MakeShared(A&&...);
template<class T,ESPMode> struct TSharedPtr{ T* Get()const; void Reset(); TSharedPtr(); TSharedPtr(std::nullptr_t); template<class U,class=std::enable_if_t<std::is_convertible_v<U*,T*>>> TSharedPtr(const TSharedRef<U>&); template<class U,class=std::enable_if_t<!std::is_same_v<U,T>&&std::is_convertible_v<U*,T*>>> TSharedPtr(const TSharedPtr<U>&); explicit operator bool()const; bool operator!()const; T* operator->()const; T& operator*()const; bool IsValid()const; TSharedRef<T> ToSharedRef()const; };
struct UGameViewportClient:UObject{ void AddViewportWidgetContent(TSharedRef<SWidget>,int32=0); void RemoveViewportWidgetContent(TSharedRef<SWidget>); };
struct ULocalPlayer:UObject{ TObjectPtr<UGameViewportClient> ViewportClient; template<class T> static T* GetSubsystem(const ULocalPlayer*); };
struct ULocalPlayerSubsystem:USubsystem{ virtual void PlayerControllerChanged(APlayerController*){} template<class T=ULocalPlayer> T* GetLocalPlayer()const; };
namespace ENetworkFailure{enum Type{X};} struct UNetDriver:UObject{};
struct UEngine:UObject{ template<class T>T* GetEngineSubsystem(); TMulticast<UWorld*,UNetDriver*,ENetworkFailure::Type,const FString&>& OnNetworkFailure(); }; extern UEngine* GEngine;
struct FReply{static FReply Handled();}; struct FCompositeFont{}; enum class EFontHinting{Default}; enum class EFontLoadingPolicy{LazyLoad}; struct FStandaloneCompositeFont:FCompositeFont{FStandaloneCompositeFont(FName,const FString&,EFontHinting,EFontLoadingPolicy);}; struct FSlateFontInfo{FSlateFontInfo();FSlateFontInfo(TSharedPtr<const FCompositeFont>,float);}; struct FSlateColor{FSlateColor(const FLinearColor&);}; struct FMargin{FMargin(float=0);FMargin(float,float);FMargin(float,float,float,float);}; namespace ESlateBrushDrawType{enum Type{Box,Image};} struct FSlateBrush{void SetResourceObject(UObject*);FVector2f ImageSize;ESlateBrushDrawType::Type DrawAs;FMargin Margin;}; struct FSlateNoResource:FSlateBrush{FSlateNoResource();};
#define ST(n) Self& Set##n(const FSlateBrush&);
struct FButtonStyle{typedef FButtonStyle Self; ST(Normal)ST(Hovered)ST(Pressed)ST(Disabled) Self& SetNormalPadding(const FMargin&);Self& SetPressedPadding(const FMargin&);};
struct FEditableTextBoxStyle{typedef FEditableTextBoxStyle Self; ST(BackgroundImageNormal)ST(BackgroundImageHovered)ST(BackgroundImageFocused)ST(BackgroundImageReadOnly) Self& SetBackgroundColor(const FSlateColor&);Self& SetForegroundColor(const FSlateColor&);Self& SetFocusedForegroundColor(const FSlateColor&);Self& SetPadding(const FMargin&);};
#undef ST
struct UTexture2D:UObject{int32 GetSizeX()const;int32 GetSizeY()const;}; struct FImageUtils{static UTexture2D* ImportFileAsTexture2D(const FString&);}; extern const FName NAME_None; struct FCoreStyle{static FSlateFontInfo GetDefaultFontStyle(const char*,int);static FCoreStyle& Get();const FSlateBrush* GetBrush(const char*);template<class T>const T& GetWidgetStyle(const char*)const;};
enum EHorizontalAlignment{HAlign_Center,HAlign_Left,HAlign_Right}; enum EVerticalAlignment{VAlign_Center,VAlign_Bottom,VAlign_Top}; enum class EVisibility{HitTestInvisible,Collapsed};
template<class P> struct TDel1{template<class U>static TDel1 CreateUObject(U*,void(U::*)(P));bool ExecuteIfBound(P)const;};
#define DECLARE_DELEGATE_OneParam(n,P) typedef TDel1<P> n
struct FSimpleDelegate{ static FSimpleDelegate CreateLambda(std::function<void()>);template<class U>static FSimpleDelegate CreateUObject(U*,void(U::*)());bool ExecuteIfBound()const; bool IsBound()const;};
#define ARG(T,n) Self& n(T);
#define FN(T,n) template<class U,class...P,class...A> Self& n(U*,T(U::*)(P...)const,A...);
struct FSlotArgs{ typedef FSlotArgs Self; Self& AutoHeight(); Self& FillHeight(float); Self& FillWidth(float); Self& AutoWidth(); ARG(FMargin,Padding) ARG(EHorizontalAlignment,HAlign) ARG(EVerticalAlignment,VAlign) Self& operator[](const TSharedRef<SWidget>&); };
struct FPaintArgs{}; struct FSlateRect{}; struct FSlateWindowElementList{}; struct FWidgetStyle{}; struct FSlateLayoutTransform{explicit FSlateLayoutTransform(const FVector2f&);}; struct FPaintGeometry{}; struct FSlateVec{operator FVector2f()const;operator FVector2D()const;}; struct FGeometry{FSlateVec GetLocalSize()const; FSlateVec AbsoluteToLocal(const FVector2D&)const; FPaintGeometry ToPaintGeometry(const FVector2f&,const FSlateLayoutTransform&)const;}; enum class ESlateDrawEffect{None};
struct FSlateDrawElement{ static void MakeBox(FSlateWindowElementList&,uint32,const FPaintGeometry&,const FSlateBrush*,ESlateDrawEffect,const FLinearColor&); };
struct ICursor{}; struct FKeyEvent{FKey GetKey()const; bool IsRepeat()const;}; struct FSlateApplication; struct IInputProcessor{virtual ~IInputProcessor(); virtual void Tick(const float,FSlateApplication&,TSharedRef<ICursor>)=0; virtual bool HandleKeyDownEvent(FSlateApplication&,const FKeyEvent&); virtual bool HandleKeyUpEvent(FSlateApplication&,const FKeyEvent&);}; struct FSlateApplication{static bool IsInitialized(); bool RegisterInputPreProcessor(TSharedPtr<IInputProcessor>); void UnregisterInputPreProcessor(TSharedPtr<IInputProcessor>); TSharedPtr<SWidget> GetKeyboardFocusedWidget()const;static FSlateApplication& Get();FVector2D GetCursorPos()const;};
struct SLeafWidget:SWidget{ virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool)const=0; virtual FVector2D ComputeDesiredSize(float)const=0; };
enum class EActiveTimerReturnType{Continue,Stop}; struct FWidgetActiveTimerDelegate{template<class U>static FWidgetActiveTimerDelegate CreateSP(U*,EActiveTimerReturnType(U::*)(double,float));};
struct FIntPoint{int32 X,Y; static const FIntPoint ZeroValue; FIntPoint(int32,int32); bool operator==(const FIntPoint&)const; bool operator!=(const FIntPoint&)const;}; namespace EWindowMode{enum Type{Fullscreen,WindowedFullscreen,Windowed};}
struct FSystemResolution{EWindowMode::Type WindowMode; static void RequestResolutionChange(int32,int32,EWindowMode::Type);}; extern FSystemResolution GSystemResolution;
struct UKismetSystemLibrary:UObject{static bool GetSupportedFullscreenResolutions(TArray<FIntPoint>&);};
#define Q(n) int32 Get##n()const; void Set##n(int32);
struct UGameUserSettings:UObject{ static UGameUserSettings* GetGameUserSettings(); FIntPoint GetScreenResolution()const,GetDesktopResolution()const; void SetScreenResolution(FIntPoint); EWindowMode::Type GetFullscreenMode()const; void SetFullscreenMode(EWindowMode::Type); bool IsVSyncEnabled()const; void SetVSyncEnabled(bool); float GetFrameRateLimit()const; void SetFrameRateLimit(float); void GetResolutionScaleInformationEx(float&,float&,float&,float&)const; void SetResolutionScaleValueEx(float); void RunHardwareBenchmark(int32=10,float=1,float=1); void ApplyHardwareBenchmarkResults(); void ApplySettings(bool); void ConfirmVideoMode(); void SaveSettings(); void LoadSettings(bool=false);
Q(OverallScalabilityLevel)Q(ViewDistanceQuality)Q(TextureQuality)Q(ShadowQuality)Q(GlobalIlluminationQuality)Q(ReflectionQuality)Q(ShadingQuality)Q(FoliageQuality)Q(VisualEffectQuality)Q(AntiAliasingQuality)Q(PostProcessingQuality) };
#undef Q
struct SCompoundWidget:SWidget{ void RegisterActiveTimer(float,FWidgetActiveTimerDelegate); struct{ void operator[](const TSharedRef<SWidget>&);}ChildSlot; };
struct STextBlock:SWidget{ struct FArguments{typedef FArguments Self; ARG(FText,Text) FN(FText,Text) ARG(FSlateFontInfo,Font) ARG(bool,AutoWrapText) ARG(FSlateColor,ColorAndOpacity) ARG(FVector2D,ShadowOffset) ARG(FLinearColor,ShadowColorAndOpacity) template<class U> Self& Text_UObject(U*,FText(U::*)()const); Self& Text_Lambda(std::function<FText()>);}; };
struct SSlider:SWidget{ struct FArguments{typedef FArguments Self; Self& Value_Lambda(std::function<float()>); Self& OnValueChanged_Lambda(std::function<void(float)>);}; };
namespace ETextCommit{enum Type{Default,OnEnter,OnUserMovedFocus,OnCleared};} struct SEditableTextBox:SWidget{ struct FArguments{typedef FArguments Self; template<class U> Self& OnTextCommitted(U*,void(U::*)(const FText&,ETextCommit::Type)); ARG(FText,Text) ARG(FText,HintText) ARG(bool,IsPassword) ARG(const FEditableTextBoxStyle*,Style) ARG(FSlateFontInfo,Font)}; FText GetText()const; void SetText(const FText&); };
struct SImage:SWidget{ struct FArguments{typedef FArguments Self; ARG(const FSlateBrush*,Image)}; };
struct SButton:SWidget{ struct FArguments{typedef FArguments Self; ARG(const FButtonStyle*,ButtonStyle) ARG(EHorizontalAlignment,HAlign) ARG(EVerticalAlignment,VAlign) FN(FSlateColor,ButtonColorAndOpacity) template<class U,class...P,class...A> Self& OnClicked(U*,FReply(U::*)(P...),A...); Self& OnClicked_Lambda(std::function<FReply()>); Self& operator[](const TSharedRef<SWidget>&);}; };
struct SBorder:SWidget{ struct FArguments{typedef FArguments Self; Self& Visibility_Lambda(std::function<EVisibility()>); ARG(FMargin,Padding) ARG(const FSlateBrush*,BorderImage) ARG(FLinearColor,BorderBackgroundColor) ARG(EHorizontalAlignment,HAlign) ARG(EVerticalAlignment,VAlign) Self& operator[](const TSharedRef<SWidget>&);}; };
struct FChildren{int32 Num()const;}; struct SVerticalBox:SWidget{ FChildren* GetChildren(); void ClearChildren(); struct FArguments{typedef FArguments Self; ARG(EVisibility,Visibility) Self& operator+(FSlotArgs&);}; static FSlotArgs& Slot(); FSlotArgs& AddSlot(); };
struct SOverlay:SWidget{ struct FArguments{typedef FArguments Self; ARG(EVisibility,Visibility) Self& operator+(FSlotArgs&);}; static FSlotArgs& Slot(); };
struct SHorizontalBox:SWidget{ struct FArguments{typedef FArguments Self; Self& operator+(FSlotArgs&);}; static FSlotArgs& Slot(); FSlotArgs& AddSlot(); }; typedef SHorizontalBox SScrollBox; struct SBox:SWidget{ struct FArguments{typedef FArguments Self; ARG(EHorizontalAlignment,HAlign) ARG(float,WidthOverride) ARG(float,HeightOverride) Self& operator[](const TSharedRef<SWidget>&);}; void SetContent(const TSharedRef<SWidget>&); }; struct SWrapBox:SWidget{ struct FArguments{typedef FArguments Self; ARG(bool,UseAllottedSize)}; FSlotArgs& AddSlot(); };
template<class T> struct TDecl{ TSharedRef<T> operator<<=(const typename T::FArguments&)const; }; template<class T> TDecl<T> MkDecl(TSharedPtr<T>&);
#define SNew(T,...) TDecl<T>()<<=typename_##T()
#undef SNew
#define SNew(T,...) TDecl<T>()<<=T::FArguments()
#define SAssignNew(v,T,...) MkDecl<T>(v)<<=T::FArguments()
#define SLATE_BEGIN_ARGS(T) struct FArguments{ typedef FArguments Self; FArguments()
#define SLATE_ARGUMENT(T,n) T _##n; Self& n(T);
#define SLATE_ATTRIBUTE(T,n) T _##n; template<class U> Self& n##_UObject(U*,T(U::*)()const);
#define SLATE_EVENT(T,n) SLATE_ARGUMENT(T,n)
#define SLATE_END_ARGS() };
// SQLite
enum class ESQLiteDatabaseOpenMode{ReadWriteCreate}; enum class ESQLitePreparedStatementStepResult{Busy,Row,Done,Error};
struct FSQLiteDatabase{ FSQLiteDatabase(); FSQLiteDatabase(const FSQLiteDatabase&)=delete; bool IsValid()const;bool Open(const TCHAR*,ESQLiteDatabaseOpenMode);bool Close();FString GetLastError()const;bool GetUserVersion(int32&)const; };
struct FSQLitePreparedStatement{ FSQLitePreparedStatement(FSQLiteDatabase&,const TCHAR*); FSQLitePreparedStatement(FSQLitePreparedStatement&&); FSQLitePreparedStatement(const FSQLitePreparedStatement&)=delete; bool IsValid()const; ESQLitePreparedStatementStepResult Step(); 
#define B(T) bool SetBindingValueByIndex(int32,T);
B(uint8)B(int32)B(int64)B(float)B(double)B(const TCHAR*)B(const FString&)B(FName)
#undef B
bool GetColumnValueByIndex(int32,int32&)const;bool GetColumnValueByIndex(int32,int64&)const;bool GetColumnValueByIndex(int32,double&)const;bool GetColumnValueByIndex(int32,FString&)const; };
template<class T> struct TFunction; template<class R,class...A> struct TFunction<R(A...)>{ TFunction(); TFunction(std::nullptr_t); template<class F,class=std::enable_if_t<std::is_invocable_r_v<R,F,A...>>> TFunction(F&&){} explicit operator bool()const; bool operator!()const; R operator()(A...)const; };
struct FJsonObject; struct FJsonValue{ FString AsString()const; bool TryGetObject(const TSharedPtr<FJsonObject>*&)const; };
struct FJsonValueObject:FJsonValue{FJsonValueObject(TSharedPtr<FJsonObject>);}; struct FJsonObject{ TMap<FString,TSharedPtr<FJsonValue>> Values; void SetStringField(const FString&,const FString&); void SetNumberField(const FString&,double); void SetArrayField(const FString&,const TArray<TSharedPtr<FJsonValue>>&); void SetObjectField(const FString&,const TSharedPtr<FJsonObject>&); bool TryGetBoolField(const TCHAR*,bool&)const; bool TryGetObjectField(const TCHAR*,const TSharedPtr<FJsonObject>*&)const; bool TryGetStringField(const TCHAR*,FString&)const; bool TryGetNumberField(const TCHAR*,int32&)const; bool TryGetArrayField(const TCHAR*,const TArray<TSharedPtr<FJsonValue>>*&)const; };
template<class C=TCHAR> struct TJsonReader{}; template<class C=TCHAR> struct TJsonReaderFactory{ static TSharedRef<TJsonReader<C>> Create(const FString&); };
template<class C=TCHAR> struct TJsonWriter{}; template<class C=TCHAR> struct TJsonWriterFactory{ static TSharedRef<TJsonWriter<C>> Create(FString*); }; struct FJsonSerializer{ static bool Serialize(const TSharedRef<FJsonObject>&,const TSharedRef<TJsonWriter<>>&); static bool Deserialize(const TSharedRef<TJsonReader<>>&,TSharedPtr<FJsonObject>&); };
struct IHttpResponse{ int32 GetResponseCode()const; const TArray<uint8>& GetContent()const; FString GetContentAsString()const; }; struct IHttpRequest;
typedef TSharedPtr<IHttpRequest,ESPMode::ThreadSafe> FHttpRequestPtr; typedef TSharedPtr<IHttpResponse,ESPMode::ThreadSafe> FHttpResponsePtr;
struct FHttpRequestCompleteDelegate{ template<class U,class...A> void BindUObject(U*,void(U::*)(FHttpRequestPtr,FHttpResponsePtr,bool,A...),A...); void BindLambda(std::function<void(FHttpRequestPtr,FHttpResponsePtr,bool)>); template<class U> void BindSP(U*,void(U::*)(FHttpRequestPtr,FHttpResponsePtr,bool)); };
struct IHttpRequest{ void SetHeader(const FString&,const FString&); void SetContentAsString(const FString&); void SetURL(const FString&); void SetVerb(const FString&); void SetTimeout(float); FHttpRequestCompleteDelegate& OnProcessRequestComplete(); bool ProcessRequest(); };
struct FHttpModule{ static FHttpModule& Get(); TSharedRef<IHttpRequest,ESPMode::ThreadSafe> CreateRequest(); };
FString BytesToHex(const uint8*,int32); int32 HexToBytes(const FString&,uint8*);
