#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/SaveGame.h"
#include "CityTypes.h"
#include "CarDrive25.h"
#include "RangeGameMode.generated.h"

class AStaticMeshActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPhysicsConstraintComponent;

UCLASS()
class URangeSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame)
    int32 Seed=0;
    UPROPERTY(SaveGame)
    TArray<int32> Released;
    UPROPERTY(SaveGame)
    TArray<FTransform> Poses;
    UPROPERTY(SaveGame)
    TArray<FTransform> Rubble;
};

struct FRangePiece
{
    UPrimitiveComponent* Mesh=nullptr;
    int32 Level=0;
    int32 Post=-1;
    bool Loose=false;
    FVector Origin;
    TArray<FVector2D> Polygon;
    TArray<int32> Neighbors;
};

UCLASS()
class ARangeGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARangeGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    int32 Shots=0;
    bool Flying=false;
    bool Manual=false;
    FString Status;
    bool OnFoot=false,AtWorks=false,East25=false;
    int Driver25=-1;
    FCarDrive25 CarMotion;
    int Nearby25() const;
    FString Navigation25() const;
    void CarAudioGlass(FVector P);
    bool Tube=false;
    float AimBlend=0;
    int MousePercent=160;
    bool DragSense=false,WaitForRelease=false;
    float HandsTime=-1;
    bool HandsOK=true;
    void TestHands(float Dt);
    int MenuFrame=-1;
    float ReloadClock=-1;
    bool ReloadOK=true;
    void TestReload(float Dt);
    void TestDaylight();
    void InitReload();
    void PoseHands(const FRotator& View,double Phase);
    void EmitBrass();
    void TickBrass(float Dt);
    void StartMagazine();
    USceneComponent *Glove[2]={},*Forearm[2]={},*Feed[2]={};
    struct FEjection {
        USceneComponent* Brass=nullptr;
        AStaticMeshActor* Vapor[2]={};
        FVector Start,Axis,Speed,Spin,Drift;
        float Age=1;
        int Bounces=0;
    };
    FEjection Ejections[10];
    int BrassIndex=0;
    USceneComponent *Spare=nullptr,*RightSleeve[2]={};
    bool AlternateMag=false;
    FVector StreakStart,StreakEnd;
    float StreakAge=1;
    AStaticMeshActor *RifleTrace[3]={};
    class UPointLightComponent* RifleLight=nullptr;
    void DrawStreak(float Dt);
    void StartStreak(FVector End);
    FRotator FootLook(FRotator View,float X,float Y) const;
    int Rockets=4;
    float TubeDelay=0;
    int Health=100,Ammo=30,Reserve=120,Defeated=0;
    float MagazineTime=0,HitMark=0;
    FVector WorksPoint=FVector(-25500,285000,3300);
    int ArmorHits=0,VisibleGuards=0;
    bool Hostiles=true;
    bool Options=false;
    bool ShowFPS=false,HasSight=false,BlockedSight=false;
    float FrameRate=0,RangeM=0;
    bool AimLimit=false;
    FVector SightPoint=FVector::ZeroVector;
    int Profile=1,DistanceIndex=2;
    int Sight() const {constexpr int R[]={250,500,1000,2000,7000};return R[DistanceIndex];}
    int Resolution() const {return Profile==0?75:Profile==1?90:100;}
    int BudgetChips() const {return Profile==0?240:Profile==1?660:1300;}
    float HitGlow=0;
    float DriveSpeed=0;
    int HullHP=100,RivalHP=100;
    enum class EModule : uint8 {Left,Right,Motor,Tower,Body};
    int PartHP[4]={100,100,100,100};
    float JamYaw=0,JamPitch=0;
    int ModuleFrame=-1;
    bool ModuleOK=true;
    bool TraceArmor(FVector From,FVector To,FVector& Point,EModule& Zone) const;
    void ApplyStrike(int Loss,EModule Zone,FVector Point);
    FVector ShotOffset();
    void CheckModules();
    bool Duel=true;
    float LockTime=0;
    bool TrackHit=false,TurretHit=false;
    float DuelClock=-1;
    bool WatchRival=false;
    float SpeedOnScreen() const {return WatchRival?FMath::Abs(RivalSpeed):FMath::Abs(DriveSpeed);}
    FString RivalAction;
    int StabilityFrame=-1,MotionFrame=-1;
    bool RawMotion=false;
    float AAHold=0;
    void MovingAA(float Dt);
    bool IsFollowing() const {return Following;}
private:
    FWindowActor Runner;
    float Fall25=-1;
    FTransform RunStart25;
    void Down25();
    void Settle25(float Dt);
    USceneComponent *Legs[2]={},*Knees[2]={},*Carbine=nullptr;
    FVector FootEye,RunOrigin,RunFeet,RunDir;
    float RunPhase=0,RunTime=0,RifleDelay=0,Stride=0,FootTest=-1,MillTest=-1;
    bool NoGuard=false,NoRunner=false,Running=false,InitialHidden=false,FirstHunt=false;
    void PrepareStreet();
    void StartWorks();
    void HideRivalStart();
    void MoveRunner(float Dt,FVector Destination);
    void ToggleFoot();
    USceneComponent *Launcher=nullptr,*RunnerTube=nullptr;
    bool FootRocket=false;
    float ArmsTime=-1,EnemyDelay=5,Incoming=0;
    FVector LaunchFrom,LaunchTo;
    AStaticMeshActor* Missile=nullptr;
    void SelectTube(bool Use);
    void FireTube();
    void HurtHull(int Loss);
    void StepArms(float Dt);
    void FireRifle();
    void InfantryTick(float Dt);
    void TestInfantry(float Dt);
    enum class ETravel : uint8 { Patrol, Pursue, Engage, Withdraw, Concealed };
    ETravel Mode=ETravel::Patrol;
    FVector Memory=FVector::ZeroVector,RouteStart,RouteGoal;
    float Lost=100,HideTimer=0,PlanDelay=0,RivalSpeed=0,ObserveTime=0;
    int RivalShots=0,PatrolIndex=0;
    double Odometer=0,TrackPhase[2]={};
    bool HuntTest=false,PatrolTest=false,ReachedCover=false,Returned=false,WasVisible=false;
    bool RelocateTest=false,KeptMemory=false,MoveCaptured=false,HideCaptured=false;
    FVector TestMemory;
    struct FRouteCell { FVector P; int Parent; float Cost; };
    TArray<FRouteCell> Frontier;
    TSet<FIntPoint> Visited;
    TArray<FVector> Route;
    int Cursor=0,BestCell=-1;
    double BestScore=0;
    UInstancedStaticMeshComponent* Shoes[2]={};
    TArray<AStaticMeshActor*> Trail;
    class UAudioComponent* RivalMotor=nullptr;
    void InitMotion();
    void ClearRoute();
    void PlanRoute(const FCollisionQueryParams& Query);
    void Navigate(float Dt,const FCollisionQueryParams& Query,bool Sees,FVector Target);
    void TrackMotion(double Step,double Turn);
    void Observe(float Dt);
    struct FRoadSurface {FVector A,B,C;};
    TArray<FRoadSurface> RoadTriangles;
    TMap<FIntPoint,TArray<int>> RoadGrid;
    double PavementZ(FVector P) const;
    double RoadHeight(FVector P,const FCollisionQueryParams& Query) const;
    USceneComponent *Opponent=nullptr,*RivalTower=nullptr,*RivalGun=nullptr,*BeltSide[2]={};
    UProceduralMeshComponent* RivalBanner=nullptr;
    class UBoxComponent *HullBox=nullptr,*TowerBox=nullptr;
    AStaticMeshActor* RoundFX=nullptr;
    UPointLightComponent *GunLight=nullptr,*FireLight[2]={};
    TArray<AStaticMeshActor*> CloudsFX,Shrapnel;
    TArray<UMaterialInstanceDynamic*> CloudMaterials;
    FVector RoundPos,RoundVelocity;
    float Reload=0,RoundAge=-1,Burn[2]={-1,-1};
    bool AutoDuel=false,RoundHit=false,TargetVisible=false;
    float DamageClock=-1;
    AStaticMeshActor* TestBarrier=nullptr;
    bool BlockedShot=false;
    bool StableAA=true;
    double SampleStart=0;
    int SampleFrames=0;
    void SampleRate();
    void SightLine(FVector Origin,FVector Ray,bool Shoot);
    void DustAt(FVector Pos,bool Brick,float Size);
    void DriftDust(float Dt);
    struct FCloud11 {
        AStaticMeshActor* Plane=nullptr;
        UMaterialInstanceDynamic* Mat=nullptr;
        FVector Pos,Drift;
        float Age=0,Life=0,Size=0;
        bool Brick=false;
    };
    TArray<FCloud11> Powder;
    int CloudCursor=0;
    float StructureClock=-1;
    void TestStructure(float Dt);
    TMap<UMaterialInstanceDynamic*,FLinearColor> RivalPaint;
    FRotator BrokenPose;
    void BuildRival();
    void ResetRival();
    void UpdateRival(float Dt);
    void HitRival(FVector Point,FVector Normal);
    TMap<UMaterialInstanceDynamic*,FLinearColor> BTRPaint;
    void BuildBTR();
    void ResetBTR();
    void UpdateBTR(float Dt);
    void HitBTR(FVector Point,FVector Normal);
    void StepBTRRound(float Dt);
    void TestBTR(float Dt);
    USceneComponent *BTRRoot=nullptr,*BMPTower=nullptr,*BTRGun=nullptr;
    class UBoxComponent *BTRHullBox=nullptr,*BMPTowerBox=nullptr;
    AActor* BTRActor=nullptr;
    AStaticMeshActor* BTRTracer=nullptr;
    class UPointLightComponent* BTRFlash=nullptr;
    int BTRHP=100,BTRShots=0;
    float BTRReload=4,BTRRoundAge=-1,BTRSpeed=0,BTRTest=-1;
    FVector BTRRoundPos,BTRRoundVel,BTRStart;
    bool BTRDead=false,BTRVisible=false,BTRTestDone=false,BTRCheckMoved=false,BTRCheckAim=false,BTRCheckStand=false;
    int BTRCheck=0,BTRArmorHits=0,BTRBurst=0,BTRMode=3;
    double BTRDist0=0,BTRDistMin=1e9;
    float BTRHitFlash=0;
    float BTRAimMax=0;
    void BurnFX(int Id,float Dt);
    void DuelDemo(float Dt);
    void FabricFlag(UProceduralMeshComponent* Cloth,bool Russian);
    int DisabledGuards=0;
    float GuardTimer=0,GuardClock=-1;
    FRandomStream GuardRandom{315};
    TArray<FWindowActor> Guards;
    void InitGuards();
    void SuppressWindows(FVector NearPoint);
    bool SawCover=false,SawReturn=false,ShowGuard=false;
    UProceduralMeshComponent* Banner=nullptr;
    void WaveBanner(float Dt);
    float BannerTime=0;
    void UpdateGuards(float Dt);
    void GuardTest(float Dt);
    void HideGuard(FWindowActor& G);
    void MoveHull(float Dt,float Gas,float Steer);
    void Suspension(float Dt);
    void RideTest(float Dt);
    void ExitDemo();
    double Spring[14]={},Ground[14]={};
    FVector ParkedPivot=FVector::ZeroVector;
    double IdleSeconds=0;
    double LiftRate=0,Incline=0,Bank=0,NoseRate=0,BankRate=0,PrevSpeed=0;
    double RideClock=-1,MaxTravel=0,MaxRoll=0,Climb=0;
    int PoleHits=0,WoodContacts=0,StoneContacts=0;
    bool ShowRide=false,ExitTest=false,SurfaceReady=false;

    void BuildTracks();
    void AnimateTracks(double Distance,double TurnRadians);
    void LoadForest();
    TArray<int> Species;
    float LodTimer=0;
    void ShotTree(int I,FVector Push);
    int SoftTarget(FVector From,FVector To,FVector& Point) const;
    int SoftKind=0;
    FVector BurstAxis=FVector::UpVector;
    TArray<AStaticMeshActor*> Spray;
    TArray<FSteelMember> Steel;
    TArray<FTipping> Tipping;
    TArray<AStaticMeshActor*> Bars;
    void BuildSteel();
    void FormSteel(FSteelMember& Beam,FVector Bend);
    void DropSteel(FSteelMember& Beam,FVector Push);
    bool StrikeSteel(UPrimitiveComponent* Hit,FVector At,FVector Push);
    void StepSteel(float Dt);
    float IndustryClock=-1;
    int Toppled=0,BentCount=0;
    void TestIndustry(float Dt);
    void RenderTrees(UProceduralMeshComponent* Mesh,int First,int Last,FVector Pivot);
    void FellTrees(FVector Position,FRotator Rotation,float Step,bool Rival=false);
    void UpdateTrees(float Dt);
    void RestoreTrees();
    void StartAudio();
    void UpdateAudio(float Dt);
    void Cue(int Slot,float Level=1.f);
    void MobilityTest(float Dt);
    void FracturePart(FCityPart& P,FVector Point,FVector Kick,FRandomStream& Random,int Count);
    void BreakFallingSlabs();
    UPROPERTY()
    TArray<TObjectPtr<class USoundWave>> Effects;
    UPROPERTY()
    TObjectPtr<class UAudioComponent> DieselLoop;
    UPROPERTY()
    TObjectPtr<class UAudioComponent> TrackLoop;
    UPROPERTY()
    TObjectPtr<class UAudioComponent> TraverseLoop;
    UPROPERTY()
    TObjectPtr<class UAudioComponent> ElevationLoop;
    float PriorYaw=0,PriorPitch=0,YawSound=0,PitchSound=0;
    bool SampledGun=false;
    void ServoAudio(float Dt);
    class UInstancedStaticMeshComponent* Links=nullptr;
    class UInstancedStaticMeshComponent* Cleats=nullptr;
    TArray<USceneComponent*> Rollers;
    TArray<FVector2D> Belt;
    TArray<double> Arc;
    double Mileage[2]={0,0};
    double Orbit=0,Elevation=15,Zoom=960;
    float Motion=0,TestDrive=-1;
    bool Ram=false,ShowDrive=false;
    int Crushed=0,Breaches=0;
    TMultiMap<FIntPoint,int> TreeCells;
    TArray<int> TreeQueue;
    TArray<FCityTree> Trees;
    TArray<UProceduralMeshComponent*> Gardens;
    double SourceTrim=0,ClippedTrim=0,OpenArea=0;
    int WindowCount=0;
    struct FDebrisSample {TWeakObjectPtr<UPrimitiveComponent> Piece;double Previous;bool Brick;};
    TArray<FDebrisSample> DustSamples;
    TArray<UProceduralMeshComponent*> ForestGroups;
    TArray<int> FallenTrees;

    void InitCity();
    void RenderBatch(int Batch,bool RefreshCollision=true);
    void StartPhysics(int Id);
    int FindHouse(UPrimitiveComponent* Hit,FVector Point) const;
    bool DamageHouse(UPrimitiveComponent* Hit,FVector Point,FVector Direction);
    void ResetCity();
    void Drive(float Dt,float Gas,float Steer);
    void ParkTank();
    void StreetStart();
    void ChaseCamera();
    void CityTest(float Dt);
    TArray<FCityHouse> Houses;
    TArray<FCityBatch> Blocks;
    TArray<int32> ByLocation,BlockId;
    float ViewTimer=0,OldRate=1,OptionsTest=-1;
    int SoftTest=-1;
    float SoftClock=0;
    void UpdateOptions(bool Save,bool Preview=false);
    bool MenuInput(float Dt);
    void ViewRange(float Dt);
    void TestSoft(float Dt);
    TMap<UPrimitiveComponent*,int> Shells,HouseBodies;
    TSet<int> ActiveHouses;
    TArray<AActor*> CityChips;
    USceneComponent* HullRoot=nullptr;
    bool Following=false;
    float CityClock=-1;
    int CityHits=0;
    bool CityShow=false;
    TArray<FVector> Water;
    bool OverWater(FVector P) const;
    float BarrelPitch=0;
    void PoseGun(float Yaw,float Pitch);
    FVector LastAim=FVector::ZeroVector;

    void BuildYard();
    void LoadSceneMesh(const TCHAR* Name,USceneComponent* Pivot=nullptr);
    void ResetView();
    UMaterialInstanceDynamic* Paint(uint32 RGB);
    UPROPERTY()
    TObjectPtr<UMaterialInterface> BaseMaterial;
    UPROPERTY()
    TMap<uint32,TObjectPtr<UMaterialInstanceDynamic>> Palette;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;
    AStaticMeshActor* Box(FVector Center,FVector Size);
    TArray<FRangePiece> Pieces;
    TArray<AStaticMeshActor*> Debris;
    TArray<UPhysicsConstraintComponent*> Ties;
    int32 Pattern=0;
    void Rebuild(int32 Seed);
    void Floor(int32 Level,FRandomStream& Random);
    void Release(int32 Index);
    void Collapse();
    void Impact(UPrimitiveComponent* Hit,FVector Point,FVector Direction);
    void Chip(const FTransform& Pose,FVector Kick);
    void SaveState();
    void LoadState();
    void BuildTank();
    struct FRoadPoint { FVector P; TMap<int,double> Links; };
    TArray<FRoadPoint> Streets;
    TArray<TWeakObjectPtr<AActor>> CarParts;
    struct FPanelNode {
        FVector Shift=FVector::ZeroVector,Set=FVector::ZeroVector,Rate=FVector::ZeroVector;
        double Load=0,Top=0;
    };
    struct FStreetCar {
        TArray<FPanelNode> Panels;
        TArray<TArray<FVector>> Skin;
        int Missing=0;
        double ActiveTime=0,MeshTime=0,MaxDent=0,MaxPress=0;
        bool Glass=false;
        FVector Pos,Dir,Slide=FVector::ZeroVector;
        double Shove=0,Shifted=0,ScrapeWait=0;
        FVector PushAxis=FVector::ZeroVector;
        int From=-1,To=-1,A=-1,B=-1,Crush=0,Turns=0;
        double Spin=0,Run=0,Bypass=0,Delay=0,Width=0,HalfZ=0,Cool=0;
        TArray<TArray<FVector>> Original;
        FVector Dent=FVector::ZeroVector;
        bool Broken=false;
        class UBoxComponent* Root=nullptr;
        FVector Start,Forward;
        double Idle25=0,Span=0,Radius=0,Speed=0,Phase=0;
        bool Wreck=false;
        float BurnTime=-1;
        UProceduralMeshComponent* Shell=nullptr;
        UProceduralMeshComponent* Distant26=nullptr;
        bool Low26=false;
        TArray<UMaterialInterface*> Finish;
        UPointLightComponent* Glow=nullptr;
        TArray<UStaticMeshComponent*> Smoke;
        TArray<UMaterialInstanceDynamic*> SmokeMats;
    };
    TArray<FStreetCar> Cars;
    bool UseCar25();
    void WheelStep25(double Dt,double Gas,double Turn,bool Brake);
    void Drive25(float Dt);
    void Park25();
    void TestDrive25();
    int Frame25=-1;
    double RideZ25=0,Spring25=0,GroundPitch25=0,GroundRoll25=0,CameraYaw25=0;
    bool Pass25=true;
    FVector Trip25;
    struct FStrike21 {
        double Dist=20000;
        int House=-1,Face=-1,Car=-1,Section=-1;
        UPrimitiveComponent* Surface=nullptr;
        FVector Point,Normal;
        bool Glass=false,Brick=false;
    };
    struct FChip21 {
        AActor* Actor=nullptr;
        FVector V,Spin;
        float Age=0;
        bool Dust=false;
    };
    struct FScar21 { TWeakObjectPtr<AActor> Mark;int House=-1; };
    TArray<FChip21> Splinters;
    TArray<FScar21> Scars;
    TMap<int,TMap<int,uint32>> PanePaint;
    TMap<UProceduralMeshComponent*,TArray<uint32>> CarPanes;
    FStrike21 RifleTrace21(FVector Eye,FVector Ray);
    void RifleImpact(const FStrike21& Hit,FVector Eye);
    void StepFragments(float Dt);
    void RestoreGlazing(FStreetCar& C);
    void ClearStrikes(TSet<int>& Changed);
    void BindScars(int House);
    int StrikeFrame=-1;
    void TestStrikes();
    bool StrikeOK=true;
    FVector TestPane,TestOut,TestBrick;
    int TestHome=-1;
    float GlassLevel=0;
    float StreetClock=-1,RamClock=-1;
    bool TrackContact=false,CapturedPress=false;
    double CarResistance=0;
    int CrossIndex=0;
    double CrossTime=-1,BaseZ=0,PeakZ=0,EntryPitch=0,ExitPitch=0,PeakBank=0,MinRun=0;
    bool CrossOK=true,OverShot=false;
    void CheckCrossing(float Dt);
    double FarTime=-1,ForestPeak=0,LastFrame=0;
    TArray<double> FarFrames;
    void MoveCars(float Dt,FVector Eye,FVector Hull,bool Demo);
    void FoldCar(FStreetCar& C,int Stage,FVector Push);
    void Deform(FStreetCar& C,FVector Point,FVector Push,double Speed);
    void PressCar(FStreetCar& C,double Dt,FVector Hull,FVector F,bool Contact);
    void Reskin(FStreetCar& C,bool Restore);
    void Shed(FStreetCar& C,int Mask,bool Glass,FVector Push);
    double PanelTop(const FStreetCar& C,FVector P,bool Belly=false) const;
    void CheckRam(float Dt);
    void InitStreet();
    void Traffic(float Dt);
    bool HitCar(UPrimitiveComponent* Component,FVector Push,bool ShellHit=true);
    void CarFire(FStreetCar& Car,float Dt,FVector Eye);
    void RestoreTraffic();
    void CheckStreet(float Dt);
    FWindowActor FallenGuard;
    FVector FallPos,FallSpeed,FallDir;
    float FallTime=-1,GroundTime=0;
    TArray<AStaticMeshActor*> Stains;
    UPrimitiveComponent* WindowSupport(int Id,FVector Home,FVector Out) const;
    void WindowFall();
    void StepBody(float Dt);
    AStaticMeshActor* Detail(USceneComponent* Base,FVector Offset,FVector Size,uint32 Color,bool Round=false);
    USceneComponent* Turret=nullptr;
    USceneComponent* Barrel=nullptr;
    AStaticMeshActor* Tracer=nullptr;
    class UPointLightComponent* Flash=nullptr;
    TArray<AStaticMeshActor*> Dust;
    FVector Muzzle,Travel,Velocity,Blast;
    float FlightAge=0,BlastAge=10,Cooldown=0,RecoilTime=0;
    void AimAt(FVector Target);
    void Fire(FVector Target);
    void AdvanceShot(float DeltaSeconds);
    float TestTime=-1,DemoTime=-1;
    bool Capture=false,Looking=false;
};

