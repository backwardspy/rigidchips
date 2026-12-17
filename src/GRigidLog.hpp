#ifndef G_RIGIDLOG_H
#define G_RIGIDLOG_H
#include <stdint.h>
#include "GRigid.hpp"

// log files (RCLOG) keep a binary copy of each chip. these types have the
// layout that GRigid had in 1.5B26, with float values and 32-bit pointers.
// thus the game can read old logs, and 1.5B26 can read new logs.
// GDPlay.hpp sets the packing to 1 and does not restore it. 1.5B26 used the
// default packing for GRigid, so we set it here.
#pragma pack(push, 8)

struct GShapeF {
	int PointN;
	GVectorF Point[64];
};

struct GHitF {
	int CheckShapeNo;
	GVectorF Pos;
	GVectorF Normal;
	float Distance;
	float Ud;
	float Us;
	float Ux;
	uint32_t Target;
	GVectorF FricV;
	GVectorF J;
};

struct GLinkF {
	int Type;
	int ID;
	uint32_t RigidB;
	uint32_t RigidB2;
	GVectorF OffsetA;
	GVectorF OffsetB;
	GVectorF Axis;
	float Angle;
	float Length;
	float SpringK;
	float DamperK;
	float FrictionK;
	float DestroyK;
	float PreDestroyRatio;
};

struct GRigidLog {
	int Type;
	int Crush;
	int ID;
	int ChipType;
	GVectorF Param;
	uint32_t Model;
	GShapeF Shape;
	GShapeF CheckShape;
	GShapeF SaveShape;
	GMatrixF Rb;
	int HitN;
	GHitF Hit[100];
	bool Fixed;
	int Ghost;
	uint32_t World;

	GVectorF X;
	GVectorF preX;
	GMatrixF R;
	GMatrixF Rt;
	GQuatF Q;
	GVectorF P;
	GVectorF L;

	GVectorF P2;
	GVectorF L2;

	GVectorF V;
	GVectorF preV;
	GVectorF W;

	float E;
	float Us;
	float Ud;
	float Ux;
	float Cd;

	float Density;
	float Volume;
	float M;
	float M_;
	GMatrix33F I;
	GMatrix33F Ib;
	GMatrix33F I_;
	GMatrix33F Ib_;

	GMatrixF TM;

	float Radius;
	GVectorF Bias;
	GVectorF TopBias;

	float TotalRadius;
	float TotalMass;
	GVectorF TotalCenter;
	GVectorF TotalCenterOfGravity;
	int TotalCount;
	int TotalCowlCount;
	int TotalHitCount;
	float MaxImpulse;

	GVectorF Ext;

	int ByeFlag;
	float Tolerant;
	float Energy;
	float ArmEnergy;
	float preF;
	uint32_t Top;
	uint32_t Parent;
	uint32_t CowlTop;
	uint32_t LinkInfo;
	int ChildCount;
	GLinkF Child[GCHILDMAX];
	int DirCode;

	char Name[128];
	float Power;
	float Power2;
	float PowerSave;

	float PowerByFuel;

	int HitLand;
	int HitObj;
	int HitChip;
	int HitBullet;

	int MeshNo;
	int FrameFlag;
	int Dir;
	float Option;
	float Color;
	float Effect;
	float UserOption;
	float UserEffect;

	double FuelMax;
	double Fuel;
	double TotalFuelMax;
	double TotalFuel;
	double TotalFuel2;

	int tmp;
};

#pragma pack(pop)

// this is the size of GRigid in the 1.5B26 x86 build.
static_assert(sizeof(GRigidLog) == 11456, "GRigidLog must keep the 1.5B26 layout");

// the log only needs to know if a pointer is NULL. a pointer that is not NULL
// must not become 0 when we make it 32 bits.
inline uint32_t GLogPointer(const void *p) {
	uint32_t v = (uint32_t)(uintptr_t)p;
	if (p != NULL && v == 0) v = 1;
	return v;
}

inline void GShapeToLog(const GShape &s, GShapeF &l) {
	l.PointN = s.PointN;
	for (int i = 0; i < 64; i++) l.Point[i] = s.Point[i];
}

inline void GShapeFromLog(const GShapeF &l, GShape &s) {
	s.PointN = l.PointN;
	for (int i = 0; i < 64; i++) s.Point[i] = l.Point[i];
}

inline void GHitToLog(const GHit &h, GHitF &l) {
	l.CheckShapeNo = h.CheckShapeNo;
	l.Pos = h.Pos;
	l.Normal = h.Normal;
	l.Distance = (float)h.Distance;
	l.Ud = (float)h.Ud;
	l.Us = (float)h.Us;
	l.Ux = (float)h.Ux;
	l.Target = GLogPointer(h.Target);
	l.FricV = h.FricV;
	l.J = h.J;
}

// the pointers stay as they are. the collision code sets Target before use.
inline void GHitFromLog(const GHitF &l, GHit &h) {
	h.CheckShapeNo = l.CheckShapeNo;
	h.Pos = l.Pos;
	h.Normal = l.Normal;
	h.Distance = l.Distance;
	h.Ud = l.Ud;
	h.Us = l.Us;
	h.Ux = l.Ux;
	h.FricV = l.FricV;
	h.J = l.J;
}

inline void GLinkToLog(const GLink &k, GLinkF &l) {
	l.Type = k.Type;
	l.ID = k.ID;
	l.RigidB = GLogPointer(k.RigidB);
	l.RigidB2 = GLogPointer(k.RigidB2);
	l.OffsetA = k.OffsetA;
	l.OffsetB = k.OffsetB;
	l.Axis = k.Axis;
	l.Angle = (float)k.Angle;
	l.Length = (float)k.Length;
	l.SpringK = (float)k.SpringK;
	l.DamperK = (float)k.DamperK;
	l.FrictionK = (float)k.FrictionK;
	l.DestroyK = (float)k.DestroyK;
	l.PreDestroyRatio = (float)k.PreDestroyRatio;
}

inline void GLinkFromLog(const GLinkF &l, GLink &k) {
	k.Type = l.Type;
	k.ID = l.ID;
	k.OffsetA = l.OffsetA;
	k.OffsetB = l.OffsetB;
	k.Axis = l.Axis;
	k.Angle = l.Angle;
	k.Length = l.Length;
	k.SpringK = l.SpringK;
	k.DamperK = l.DamperK;
	k.FrictionK = l.FrictionK;
	k.DestroyK = l.DestroyK;
	k.PreDestroyRatio = l.PreDestroyRatio;
}

inline void GRigidToLog(const GRigid &r, GRigidLog &l) {
	memset(&l, 0, sizeof(l));
	l.Type = r.Type;
	l.Crush = r.Crush;
	l.ID = r.ID;
	l.ChipType = r.ChipType;
	l.Param = r.Param;
	l.Model = GLogPointer(r.Model);
	GShapeToLog(r.Shape, l.Shape);
	GShapeToLog(r.CheckShape, l.CheckShape);
	GShapeToLog(r.SaveShape, l.SaveShape);
	l.Rb = r.Rb;
	l.HitN = r.HitN;
	for (int i = 0; i < 100; i++) GHitToLog(r.Hit[i], l.Hit[i]);
	l.Fixed = r.Fixed;
	l.Ghost = r.Ghost;
	l.World = GLogPointer(r.World);

	l.X = r.X;
	l.preX = r.preX;
	l.R = r.R;
	l.Rt = r.Rt;
	l.Q = r.Q;
	l.P = r.P;
	l.L = r.L;
	l.P2 = r.P2;
	l.L2 = r.L2;
	l.V = r.V;
	l.preV = r.preV;
	l.W = r.W;

	l.E = (float)r.E;
	l.Us = (float)r.Us;
	l.Ud = (float)r.Ud;
	l.Ux = (float)r.Ux;
	l.Cd = (float)r.Cd;
	l.Density = (float)r.Density;
	l.Volume = (float)r.Volume;
	l.M = (float)r.M;
	l.M_ = (float)r.M_;
	l.I = r.I;
	l.Ib = r.Ib;
	l.I_ = r.I_;
	l.Ib_ = r.Ib_;
	l.TM = r.TM;

	l.Radius = (float)r.Radius;
	l.Bias = r.Bias;
	l.TopBias = r.TopBias;
	l.TotalRadius = (float)r.TotalRadius;
	l.TotalMass = (float)r.TotalMass;
	l.TotalCenter = r.TotalCenter;
	l.TotalCenterOfGravity = r.TotalCenterOfGravity;
	l.TotalCount = r.TotalCount;
	l.TotalCowlCount = r.TotalCowlCount;
	l.TotalHitCount = r.TotalHitCount;
	l.MaxImpulse = (float)r.MaxImpulse;
	l.Ext = r.Ext;

	l.ByeFlag = r.ByeFlag;
	l.Tolerant = (float)r.Tolerant;
	l.Energy = (float)r.Energy;
	l.ArmEnergy = (float)r.ArmEnergy;
	l.preF = (float)r.preF;
	l.Top = GLogPointer(r.Top);
	l.Parent = GLogPointer(r.Parent);
	l.CowlTop = GLogPointer(r.CowlTop);
	l.LinkInfo = GLogPointer(r.LinkInfo);
	l.ChildCount = r.ChildCount;
	for (int i = 0; i < GCHILDMAX; i++) GLinkToLog(r.Child[i], l.Child[i]);
	l.DirCode = r.DirCode;

	memcpy(l.Name, r.Name, sizeof(l.Name));
	l.Power = (float)r.Power;
	l.Power2 = (float)r.Power2;
	l.PowerSave = (float)r.PowerSave;
	l.PowerByFuel = (float)r.PowerByFuel;
	l.HitLand = r.HitLand;
	l.HitObj = r.HitObj;
	l.HitChip = r.HitChip;
	l.HitBullet = r.HitBullet;
	l.MeshNo = r.MeshNo;
	l.FrameFlag = r.FrameFlag;
	l.Dir = r.Dir;
	l.Option = (float)r.Option;
	l.Color = (float)r.Color;
	l.Effect = (float)r.Effect;
	l.UserOption = (float)r.UserOption;
	l.UserEffect = (float)r.UserEffect;

	l.FuelMax = r.FuelMax;
	l.Fuel = r.Fuel;
	l.TotalFuelMax = r.TotalFuelMax;
	l.TotalFuel = r.TotalFuel;
	l.TotalFuel2 = r.TotalFuel2;
	l.tmp = r.tmp;
}

// this copies the values only. the caller must set the pointers.
inline void GRigidFromLog(const GRigidLog &l, GRigid &r) {
	r.Type = l.Type;
	r.Crush = l.Crush;
	r.ID = l.ID;
	r.ChipType = l.ChipType;
	r.Param = l.Param;
	GShapeFromLog(l.Shape, r.Shape);
	GShapeFromLog(l.CheckShape, r.CheckShape);
	GShapeFromLog(l.SaveShape, r.SaveShape);
	r.Rb = l.Rb;
	r.HitN = l.HitN;
	for (int i = 0; i < 100; i++) GHitFromLog(l.Hit[i], r.Hit[i]);
	r.Fixed = l.Fixed;
	r.Ghost = l.Ghost;

	r.X = l.X;
	r.preX = l.preX;
	r.R = l.R;
	r.Rt = l.Rt;
	r.Q = l.Q;
	r.P = l.P;
	r.L = l.L;
	r.P2 = l.P2;
	r.L2 = l.L2;
	r.V = l.V;
	r.preV = l.preV;
	r.W = l.W;

	r.E = l.E;
	r.Us = l.Us;
	r.Ud = l.Ud;
	r.Ux = l.Ux;
	r.Cd = l.Cd;
	r.Density = l.Density;
	r.Volume = l.Volume;
	r.M = l.M;
	r.M_ = l.M_;
	r.I = l.I;
	r.Ib = l.Ib;
	r.I_ = l.I_;
	r.Ib_ = l.Ib_;
	r.TM = l.TM;

	r.Radius = l.Radius;
	r.Bias = l.Bias;
	r.TopBias = l.TopBias;
	r.TotalRadius = l.TotalRadius;
	r.TotalMass = l.TotalMass;
	r.TotalCenter = l.TotalCenter;
	r.TotalCenterOfGravity = l.TotalCenterOfGravity;
	r.TotalCount = l.TotalCount;
	r.TotalCowlCount = l.TotalCowlCount;
	r.TotalHitCount = l.TotalHitCount;
	r.MaxImpulse = l.MaxImpulse;
	r.Ext = l.Ext;

	r.ByeFlag = l.ByeFlag;
	r.Tolerant = l.Tolerant;
	r.Energy = l.Energy;
	r.ArmEnergy = l.ArmEnergy;
	r.preF = l.preF;
	r.ChildCount = l.ChildCount;
	for (int i = 0; i < GCHILDMAX; i++) GLinkFromLog(l.Child[i], r.Child[i]);
	r.DirCode = l.DirCode;

	memcpy(r.Name, l.Name, sizeof(r.Name));
	r.Power = l.Power;
	r.Power2 = l.Power2;
	r.PowerSave = l.PowerSave;
	r.PowerByFuel = l.PowerByFuel;
	r.HitLand = l.HitLand;
	r.HitObj = l.HitObj;
	r.HitChip = l.HitChip;
	r.HitBullet = l.HitBullet;
	r.MeshNo = l.MeshNo;
	r.FrameFlag = l.FrameFlag;
	r.Dir = l.Dir;
	r.Option = l.Option;
	r.Color = l.Color;
	r.Effect = l.Effect;
	r.UserOption = l.UserOption;
	r.UserEffect = l.UserEffect;

	r.FuelMax = l.FuelMax;
	r.Fuel = l.Fuel;
	r.TotalFuelMax = l.TotalFuelMax;
	r.TotalFuel = l.TotalFuel;
	r.TotalFuel2 = l.TotalFuel2;
	r.tmp = l.tmp;
}

#endif
