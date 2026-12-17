#ifndef G_GPLAYERS_H
#define G_GPLAYERS_H
#include "GRigid.hpp"
#include "GDPlay.hpp"

// the network packets have no padding. 1.5B26 also has no padding.
#pragma pack(push, 1)
#define GRECEIVEMAX 513
typedef struct {
	short		code;
	BYTE		data[256];
} GSTREAM;
typedef struct {
	short		code;
	GCHIPDATA	data[GRECEIVEMAX * 2];
} GCHIPSTREAM;


typedef struct {
	MYAPP_PLAYER_INFO info;
	DWORD	size;
	GCHIPDATA	data[GRECEIVEMAX * 2];
} GRECEIVEDATA;

// network data uses float types, so it stays compatible with 1.5B26.
typedef struct {
	GVectorF Pos;
	GVectorF Vec;
	float Power;
	float Size;
	GVectorF Tar;
	float Dist;
	DWORD dpnid;
} GBULLETDATA;
#define GBULLETDATAMAX 100
typedef struct {
	short		code;
	GBULLETDATA	data[GBULLETDATAMAX];
} GBULLESTREAM;

typedef struct {
	int Type;
	GVectorF Pos;
	float Power;
} GEXPDATA;

#define GEXPDATAMAX 100
typedef struct {
	short		code;
	GEXPDATA	data[GEXPDATAMAX];
} GEXPSTREAM;

typedef struct {
	int Type;
	GVectorF Pos;
	float Power;
	DWORD dpnid;
} GEXPDATA2;

static_assert(sizeof(GBULLETDATA) == 52, "GBULLETDATA must keep the 1.5B26 layout");
static_assert(sizeof(GEXPDATA) == 20, "GEXPDATA must keep the 1.5B26 layout");
static_assert(sizeof(GEXPDATA2) == 24, "GEXPDATA2 must keep the 1.5B26 layout");

typedef struct {
	short		code;
	GEXPDATA2	data[GEXPDATAMAX];
} GEXPSTREAM2;
typedef struct {
	int team;
	int haveArm;
	int crush;
	int init;
	int reset;
	int yforce;
	int scenarioCode;

	float x, y, z;
	float w1, w2;
	float ww1, ww2;
	float maxY;
	DWORD time;
	DWORD time2;
	DWORD rtime;
	DWORD rtime2;
	short sendtime;
	short sendtime2;
	DWORD span;
	DWORD span2;
	GRECEIVEDATA	ReceiveData;
	int ChipCount;

	int Jet[GRECEIVEMAX];
	GVector	X[GRECEIVEMAX];
	GVector	X2[GRECEIVEMAX];
} GPLAYERDATA;

typedef struct {
	unsigned long ver_team;
	long haveArm;
	long crush;
	long init;
	long reset;
	long yforce;
	unsigned long base_fps;
	long scenarioCode;
	float dummyf1;
	float dummyf2;
	float dummyf3;
} GMYDATA;

typedef struct {
	short		code;
	GMYDATA	data;
} GINFOSTREAM;
// the Win32 build, the x64 build and 1.5B26 must use these sizes. if a size
// changes, netplay with 1.5B26 does not work.
static_assert(sizeof(GCHIPDATA) == 16, "GCHIPDATA must keep the 1.5B26 layout");
static_assert(sizeof(GSTREAM) == 258, "GSTREAM must keep the 1.5B26 layout");
static_assert(sizeof(GCHIPSTREAM) == 16418, "GCHIPSTREAM must keep the 1.5B26 layout");
static_assert(sizeof(GBULLESTREAM) == 5202, "GBULLESTREAM must keep the 1.5B26 layout");
static_assert(sizeof(GEXPSTREAM) == 2002, "GEXPSTREAM must keep the 1.5B26 layout");
static_assert(sizeof(GEXPSTREAM2) == 2402, "GEXPSTREAM2 must keep the 1.5B26 layout");
static_assert(sizeof(GMYDATA) == 44, "GMYDATA must keep the 1.5B26 layout");
static_assert(sizeof(GINFOSTREAM) == 46, "GINFOSTREAM must keep the 1.5B26 layout");
#pragma pack(pop)
#endif

