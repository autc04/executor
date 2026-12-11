/* Copyright 1994 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

#include <stdio.h>
#include <time.h>
#include <assert.h>
#include <base/mactype.h> /* GUEST<>: the on-disk fields are big-endian */
/*
 * NOTE: All the info here has been grabbed from hfs/hfs.h.
 *   I don't expect this stuff to change, but you never know ...
 */

#if !defined(_MKVOL_INTERNAL_H_)
#define _MKVOL_INTERNAL_H_

#if defined(__alpha) || defined(i386) || defined(__BORLANDC__) || defined(__x86_64__) || defined(__LITTLE_ENDIAN__)
#define LITTLEENDIAN
#elif defined(mc68000) || defined(powerpc) || defined(__ppc__) || defined(__BIG_ENDIAN__)
#else
#error "I don't know enough about this machine"
#endif

#define TICK(str) (((LONGINT)(unsigned char)str[0] << 24) | ((LONGINT)(unsigned char)str[1] << 16) | ((LONGINT)(unsigned char)str[2] << 8) | ((LONGINT)(unsigned char)str[3] << 0))

#if !defined(LITTLEENDIAN)

#define rhs (rhs)
#define rhs (rhs)
#define rhs (rhs)
#define rhs (rhs)
#define rhs (rhs)
#define rhs (rhs)
#define rhs (rhs)

#else /* defined(LITTLEENDIAN) */

#define CWCreal(rhs) \
    ((signed short)((((rhs) << 8) & 0xFF00) | (((rhs) >> 8) & 0x00FF)))

#define CLCreal(rhs) (((((unsigned int)(rhs)&0x000000FF) << 24) | (((unsigned int)(rhs)&0x0000FF00) << 8) | (((unsigned int)(rhs)&0x00FF0000) >> 8) | (((unsigned int)(rhs)&0xFF000000) >> 24)))

#define rhs CWCreal(rhs)
#define rhs CWCreal(rhs)
#define rhs CLCreal(rhs)
#define rhs CLCreal(rhs)
#define rhs (rhs)
#define rhs (rhs)

#endif /* defined(LITTLEENDIAN) */

#define fInvisible 16384

#pragma pack(push, 2)

typedef unsigned int OSType;

typedef struct
{
    Executor::GUEST<int16_t> v;
    Executor::GUEST<int16_t> h;
} Point;

typedef struct
{
    Executor::GUEST<uint32_t> fdType;
    Executor::GUEST<uint32_t> fdCreator;
    Executor::GUEST<uint16_t> fdFlags;
    Point fdLocation;
    Executor::GUEST<uint16_t> fdFldr;
} FInfo;

typedef struct
{
    Executor::GUEST<uint16_t> blockstart;
    Executor::GUEST<uint16_t> blockcount;
} xtntdesc, xtntrec[3]; /* WILL NEED Cx() */

typedef struct
{
    Executor::GUEST<uint16_t> drSigWord; /* 0 */
    Executor::GUEST<int32_t> drCrDate; /* 2 */
    Executor::GUEST<int32_t> drLsMod; /* 6 */
    Executor::GUEST<uint16_t> drAtrb; /* 10 */
    Executor::GUEST<uint16_t> drNmFls; /* 12 */
    Executor::GUEST<uint16_t> drVBMSt; /* 14 */
    Executor::GUEST<uint16_t> drAllocPtr; /* 16 */
    Executor::GUEST<uint16_t> drNmAlBlks; /* 18 */
    Executor::GUEST<int32_t> drAlBlkSiz; /* 20 */
    Executor::GUEST<int32_t> drClpSiz;
    Executor::GUEST<uint16_t> drAlBlSt;
    Executor::GUEST<int32_t> drNxtCNID;
    Executor::GUEST<uint16_t> drFreeBks;
    unsigned char drVN[28];
    Executor::GUEST<int32_t> drVolBkUp;
    Executor::GUEST<uint16_t> drVSeqNum;
    Executor::GUEST<int32_t> drWrCnt;
    Executor::GUEST<int32_t> drXTClpSiz;
    Executor::GUEST<int32_t> drCTClpSiz;
    Executor::GUEST<uint16_t> drNmRtDirs;
    Executor::GUEST<int32_t> drFilCnt;
    Executor::GUEST<int32_t> drDirCnt;
    Executor::GUEST<int32_t> drFndrInfo[8];
    Executor::GUEST<uint16_t> drVCSize;
    Executor::GUEST<uint16_t> drVCBMSize;
    Executor::GUEST<uint16_t> drCtlCSize;
    Executor::GUEST<int32_t> drXTFlSize;
    xtntrec drXTExtRec;
    Executor::GUEST<int32_t> drCTFlSize;
    xtntrec drCTExtRec;
} volumeinfo, *volumeinfoPtr, **volumeinfoHandle;

typedef struct
{
    Executor::GUEST<int32_t> ndFLink;
    Executor::GUEST<int32_t> ndBLink;
    unsigned char ndType;
    char ndLevel;
    Executor::GUEST<int16_t> ndNRecs;
    Executor::GUEST<uint16_t> idunno;
} btnode;

typedef enum { indexnode,
               leafnode = 0xFF } btnodetype;

typedef struct
{
    unsigned char ckrKeyLen;
    char ckrResrv1;
    Executor::GUEST<int32_t> ckrParID;
    unsigned char ckrCName[32];
} catkey;

typedef struct
{
    unsigned char xkrKeyLen;
    unsigned char xkrFkType;
    Executor::GUEST<int32_t> xkrFNum;
    Executor::GUEST<uint16_t> xkrFABN;
} xtntkey;

typedef union {
    unsigned char keylen;
    catkey catk;
    xtntkey xtntk;
} anykey;

#define FILETYPE 2

typedef struct
{
    char cdrType;
    char cdrResrv2;
    char filFlags;
    char filTyp;
    FInfo filUsrWds; /* not sure what form */
    Executor::GUEST<int32_t> filFlNum;
    Executor::GUEST<uint16_t> filStBlk; /* I don't think this is used */
    Executor::GUEST<int32_t> filLgLen;
    Executor::GUEST<int32_t> filPyLen;
    Executor::GUEST<uint16_t> filRStBlk; /* not used? */
    Executor::GUEST<int32_t> filRLgLen;
    Executor::GUEST<int32_t> filRPyLen;
    Executor::GUEST<int32_t> filCrDat;
    Executor::GUEST<int32_t> filMdDat;
    Executor::GUEST<int32_t> filBkDat;
    Executor::GUEST<int32_t> filFndrInfo[4];
    Executor::GUEST<uint16_t> filClpSize;
    xtntrec filExtRec;
    xtntrec filRExtRec;
    Executor::GUEST<int32_t> filResrv;
} filerec;

#define DIRTYPE 1

typedef struct
{
    char cdrType;
    char cdrResrv2;
    Executor::GUEST<uint16_t> dirFlags;
    Executor::GUEST<uint16_t> dirVal;
    Executor::GUEST<int32_t> dirDirID;
    Executor::GUEST<int32_t> dirCrDat;
    Executor::GUEST<int32_t> dirMdDat;
    Executor::GUEST<int32_t> dirBkDat;
    Executor::GUEST<int32_t> dirUsrInfo[4];
    Executor::GUEST<int32_t> dirFndrInfo[4];
    Executor::GUEST<int32_t> dirResrv[4];
} directoryrec;

#define THREADTYPE 3

typedef struct
{
    char cdrType;
    char cdrResrv2;
    char thdResrv[8];
    Executor::GUEST<int32_t> thdParID;
    unsigned char thdCName[32];
} threadrec;

typedef enum { datafork,
               resourcefork = 0xFF } forktype;

typedef enum { databusy,
               resourcebusy,
               eitherbusy } busyconcern_t;

typedef enum { reading,
               writing } accesstype;

typedef struct
{
    Executor::GUEST<int32_t> flink; /* 0 */
    Executor::GUEST<int32_t> blink; /* 4 */
    unsigned char type; /* 8 */
    unsigned char dummy; /* 9 */
    Executor::GUEST<uint16_t> hesthreejim; /* 10 */
    Executor::GUEST<int32_t> height; /* 12 */
    Executor::GUEST<int32_t> root; /* 16 */
    Executor::GUEST<int32_t> numentries; /* 20 */
    Executor::GUEST<int32_t> firstleaf; /* 24 */
    Executor::GUEST<int32_t> lastleaf; /* 28 */
    Executor::GUEST<uint16_t> btnodesize; /* 32 */
    Executor::GUEST<uint16_t> indexkeylen; /* 34 */
    Executor::GUEST<int32_t> nnodes; /* 36 */
    Executor::GUEST<int32_t> nfreenodes; /* 40 */
    unsigned char reserved[72]; /* 44 */
    unsigned char dummy2[132]; /* 116 */
    unsigned char map[256]; /* 248 */
    Executor::GUEST<int32_t> unknown2[2]; /* 504 */
} btblock0;

#pragma pack(pop)

#endif
