#include "cps.h"
// CPS - Draw

UINT8 CpsRecalcPal = 0;			// Flag - If it is 1, recalc the whole palette

static INT32 LayerCont;
INT32 nStartline, nEndline;
INT32 nRasterline[MAX_RASTER + 2];

INT32 nCpsLcReg = 0;						// Address of layer controller register
INT32 CpsLayEn[6] = {0, 0, 0, 0, 0, 0};	// bits for layer enable
INT32 MaskAddr[4] = {0, 0, 0, 0};

INT32 nCpsScreenWidth = 384;
INT32 nCpsScreenHeight = 224;
INT32 nCpsGlobalXOffset = 0;
INT32 nCpsGlobalYOffset = 0;

INT32 CpsLayer1XOffs = 0;
INT32 CpsLayer2XOffs = 0;
INT32 CpsLayer3XOffs = 0;
INT32 CpsLayer1YOffs = 0;
INT32 CpsLayer2YOffs = 0;
INT32 CpsLayer3YOffs = 0;

INT32 Cps1DisableBgHi = 0;
INT32 CpsDisableRowScroll = 0;

INT32 Cps1OverrideLayers = 0;
INT32 nCps1Layers[4] = { -1, -1, -1, -1 };
INT32 nCps1LayerOffs[3] = { -1, -1, -1 };

static void Cps1Layers();
static void Cps2Layers();

typedef INT32  (*CpsObjDrawDoFn)(INT32,INT32);
typedef INT32  (*CpsScrXDrawDoFn)(UINT8 *,INT32,INT32);
typedef void (*CpsLayersDoFn)();
typedef INT32  (*CpsrPrepareDoFn)();
typedef INT32  (*CpsrRenderDoFn)();

CpsObjDrawDoFn  CpsObjDrawDoX;
CpsScrXDrawDoFn CpsScr1DrawDoX;
CpsScrXDrawDoFn CpsScr3DrawDoX;
CpsLayersDoFn   CpsLayersDoX;
CpsrPrepareDoFn CpsrPrepareDoX;
CpsrRenderDoFn  CpsrRenderDoX;

void DrawFnInit()
{
	if(Cps == 2) {
		CpsLayersDoX   = Cps2Layers;
		CpsScr1DrawDoX = Cps2Scr1Draw;
		CpsScr3DrawDoX = Cps2Scr3Draw;
		CpsObjDrawDoX  = Cps2ObjDraw;
		CpsrPrepareDoX = Cps2rPrepare;
		CpsrRenderDoX  = Cps2rRender;
	} else {
		CpsLayersDoX   = Cps1Layers;
		CpsScr1DrawDoX = Cps1Scr1Draw;
		CpsScr3DrawDoX = Cps1Scr3Draw;
		CpsObjDrawDoX  = Cps1ObjDraw;
		CpsrPrepareDoX = Cps1rPrepare;
		CpsrRenderDoX  = Cps1rRender;
	}
}

static INT32 DrawScroll1(INT32 i)
{
	// Draw Scroll 1
	INT32 nOff, nScrX, nScrY;
	UINT8 *Find;

	nOff = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x02)));
	if (Cps1OverrideLayers && nCps1LayerOffs[0] != -1) {
		nOff = BURN_ENDIAN_SWAP_INT16(nCps1LayerOffs[0]);
	}

	// Get scroll coordinates
	nScrX = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x0c))); // Scroll 1 X
	nScrY = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x0e))); // Scroll 1 Y

	nScrX += 0x40 - nCpsGlobalXOffset;

//	bprintf(PRINT_NORMAL, _T("1 %x, %x, %x\n"), nOff, nScrX, nScrY);

	nScrX += CpsLayer1XOffs;
	nScrY += 0x10 - nCpsGlobalYOffset;
	nScrY += CpsLayer1YOffs;
	nOff <<= 8;
	nOff &= 0xffc000;
	Find = CpsFindGfxRam(nOff, 0x4000);
	if (Find == NULL) {
		return 1;
	}
	CpsScr1DrawDoX(Find, nScrX, nScrY);
	return 0;
}

static INT32 DrawScroll2Init(INT32 i)
{
	// Draw Scroll 2
	INT32 nScr2Off; INT32 n;

	nScr2Off = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x04)));
	if (Cps1OverrideLayers && nCps1LayerOffs[1] != -1) {
		nScr2Off = BURN_ENDIAN_SWAP_INT16(nCps1LayerOffs[1]);
	}

	// Get scroll coordinates
	nCpsrScrX= BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x10))); // Scroll 2 X
	nCpsrScrY= BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x12))); // Scroll 2 Ytess

	// Get row scroll information
	n = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x22)));

	nScr2Off <<= 8;

	nCpsrScrX += 0x40 - nCpsGlobalXOffset;

//	bprintf(PRINT_NORMAL, _T("2 %x, %x, %x\n"), nScr2Off, nCpsrScrX, nCpsrScrY);

	nCpsrScrX += CpsLayer2XOffs;
	nCpsrScrX &= 0x03FF;

	nCpsrScrY += 0x10 - nCpsGlobalYOffset;
	nCpsrScrY += CpsLayer2YOffs;
	nCpsrScrY &= 0x03FF;

	nScr2Off &= 0xFFC000;
	CpsrBase = CpsFindGfxRam(nScr2Off, 0x4000);
	if (CpsrBase == NULL) {
		return 1;
	}

	CpsrRows = NULL;

	if ((n & 1) && !CpsDisableRowScroll) {
		INT32 nTab, nStart;
		// Find row scroll table:

		nTab = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x08)));
		nStart = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x20)));

		nTab <<= 8;
		nTab &= 0xFFF800; // Vampire - Row scroll effect in VS screen background

		CpsrRows = (UINT16 *)CpsFindGfxRam(nTab, 0x0800);

		// Find start offset
		nCpsrRowStart = nStart + 16;
	}

	CpsrPrepareDoX();
	return 0;
}

inline static INT32 DrawScroll2Exit()
{
	CpsrBase = NULL;
	nCpsrScrX = 0;
	nCpsrScrY = 0;
	CpsrRows = NULL;
	return 0;
}

inline static INT32 DrawScroll2Do()
{
	if (CpsrBase == NULL) {
		return 1;
	}
	CpsrRenderDoX();
	return 0;
}

static INT32 DrawScroll3(INT32 i)
{
	// Draw Scroll 3
	INT32 nOff, nScrX, nScrY;
	UINT8 *Find;

	nOff = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x06)));
	if (Cps1OverrideLayers && nCps1LayerOffs[2] != -1) {
		nOff = BURN_ENDIAN_SWAP_INT16(nCps1LayerOffs[2]);
	}

	// Get scroll coordinates
	nScrX = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x14))); // Scroll 3 X
	nScrY = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[i] + 0x16))); // Scroll 3 Y

	nScrX += 0x40 - nCpsGlobalXOffset;

//	bprintf(PRINT_NORMAL, _T("3 %x, %x, %x\n"), nOff, nScrX, nScrY);

	nScrX += CpsLayer3XOffs;
	nScrY += 0x10 - nCpsGlobalYOffset;
	nScrY += CpsLayer3YOffs;

	nOff <<= 8;
	nOff &= 0xffc000;
	Find=CpsFindGfxRam(nOff, 0x4000);
	if (Find == NULL) {
		return 1;
	}
	CpsScr3DrawDoX(Find, nScrX, nScrY);
	return 0;
}

// Star Control bit and other info's RE by loic.petit @ https://gitlab.com/loic.petit/cps2-reverse/-/blob/master/DLs/DL-0921/doc/star-raster.md
static INT32 DrawStar(INT32 nLayer)
{
	INT32 nStar, nStarXPos, nStarYPos, nStarColour;
	UINT8* pStar = CpsStar + (nLayer << 12);

	for (nStar = 0; nStar < 0x1000; nStar++) {
		nStarColour = pStar[nStar];

		if (nStarColour != 0x0F) {
			nStarXPos = (((nStar >> 8) << 5) - BURN_ENDIAN_SWAP_INT16(*((INT16*)(CpsSaveReg[0] + 0x18 + (nLayer << 2)))) + (nStarColour & 0x1F) - 64) & 0x01FF;
			nStarYPos = ((nStar & 0xFF) - BURN_ENDIAN_SWAP_INT16(*((INT16*)(CpsSaveReg[0] + 0x1A + (nLayer << 2)))) - 16) & 0xFF;

			if (nStarXPos < nCpsScreenWidth && nStarYPos < nCpsScreenHeight) {
				nStarColour = ((nStarColour & 0xE0) >> 1) + ((GetCurrentFrame() >> 4) % ((nStarColour & 0x80) ? 0xe : 0xf));
				PutPix(pBurnDraw + (nBurnPitch * nStarYPos) + (nBurnBpp * nStarXPos), CpsPal[0x0800 + (nLayer << 9) + nStarColour]);
			}
		}
	}

	return 0;
}

static void Cps1Layers()
{
  INT32 Draw[4]={-1,-1,-1,-1};
  INT32 nDrawMask=0;
  INT32 i=0;

  nDrawMask=1; // Sprites always on
  LayerCont = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[0] + nCpsLcReg)));
  // Get correct bits from Layer Controller
  if (LayerCont & CpsLayEn[1]) nDrawMask|=2;
  if (LayerCont & CpsLayEn[2]) nDrawMask|=4;
  if (LayerCont & CpsLayEn[3]) nDrawMask|=8;
  nDrawMask&=nBurnLayer;   // User choice of layers to display
  
  // Layer control:
  Draw[0]=(LayerCont>>12)&3; // top layer
  Draw[1]=(LayerCont>>10)&3;
  Draw[2]=(LayerCont>> 8)&3;
  Draw[3]=(LayerCont>> 6)&3; // bottom layer (most covered up)
  
  if (Cps1OverrideLayers) {
	nDrawMask = 1;
	Draw[0] = nCps1Layers[0];
	Draw[1] = nCps1Layers[1];
	Draw[2] = nCps1Layers[2];
	Draw[3] = nCps1Layers[3];
	if (Draw[1] != -1) nDrawMask |= 2;
	if (Draw[2] != -1) nDrawMask |= 4;
	if (Draw[3] != -1) nDrawMask |= 8;
	nDrawMask &= nBurnLayer;
  }
  
  // Check for repeated layers and if there are any, the lower layer is omitted
#define CRP(a,b) if (Draw[a]==Draw[b]) Draw[b]=-1;
  CRP(0,1) CRP(0,2) CRP(0,3) CRP(1,2) CRP(1,3) CRP(2,3)
#undef CRP

  for (i = 0; i < 2; i++) {
	  if (LayerCont & CpsLayEn[4 + i]) {
		  DrawStar(i);
	  }
  }

  // prepare layer 2
  DrawScroll2Init(0);

  // draw layers, bottom -> top
  for (i=3;i>=0;i--)
  {
    INT32 n=Draw[i]; // Find out which layer to draw

    if (n==0) {
	  if (nDrawMask & 1)  CpsObjDrawDoX(0,7);

	  if (!Cps1DisableBgHi && i+1 < 4) {
		nBgHi=1;
		switch (Draw[i+1]) {
			case 1:
				if (nDrawMask & 2) 	DrawScroll1(0);
				break;
			case 2:
				if (nDrawMask & 4)  DrawScroll2Do();
				break;
			case 3:
				if (nDrawMask & 8)  DrawScroll3(0);
				break;
		}
		nBgHi=0;
	  }
	}

    // Then Draw the scroll layer on top
    switch (n) {
		case 1:
			if (nDrawMask & 2) DrawScroll1(0);
			break;
		case 2:
			if (nDrawMask & 4) DrawScroll2Do();
			break;
		case 3:
			if (nDrawMask & 8) DrawScroll3(0);
			break;
	}
  }

  DrawScroll2Exit();
}

static void Cps2Layers()
{
	INT32 Draw[MAX_RASTER][4];
	INT32 Prio[MAX_RASTER][4];
	INT32 nDrawMask[MAX_RASTER];

	CpsObjDrawInit();

	INT32 nSlice = 0;
	do {
		LayerCont = BURN_ENDIAN_SWAP_INT16(*((UINT16 *)(CpsSaveReg[nSlice] + nCpsLcReg)));

		// Determine which layers are enabled
		nDrawMask[nSlice] = 1;								// Sprites always on
		if (LayerCont & CpsLayEn[1]) nDrawMask[nSlice] |= 2;
		if (LayerCont & CpsLayEn[2]) nDrawMask[nSlice] |= 4;
		if (LayerCont & CpsLayEn[3]) nDrawMask[nSlice] |= 8;
		nDrawMask[nSlice] &= nBurnLayer;					// User choice of layers to display

		// Determine layerö priority:
		Draw[nSlice][3] = (LayerCont >> 12) & 3;			// top layer
		Draw[nSlice][2] = (LayerCont >> 10) & 3;
		Draw[nSlice][1] = (LayerCont >> 8) & 3;
		Draw[nSlice][0] = (LayerCont >> 6) & 3;				// bottom layer (most covered up)

		// Determine layer-sprite priority (layer >= sprites -> layer on top)
		INT32 nLayPri = (CpsSaveFrg[0][4] << 8) | CpsSaveFrg[0][5];	// Layer priority register at word (400004)
		Prio[nSlice][3] = (nLayPri >> 12) & 7;
		Prio[nSlice][2] = (nLayPri >> 8) & 7;
		Prio[nSlice][1] = (nLayPri >> 4) & 7;
		Prio[nSlice][0] = 0;

		// Check for repeated layers (if found, discard the lower layer)
#define CRP(a, b) if (Draw[nSlice][a] == Draw[nSlice][b]) Draw[nSlice][b] = -1;
		CRP(3, 2) CRP(3, 1) CRP(2, 1) CRP(3, 0) CRP(2, 0) CRP(1, 0)
#undef CRP

		// Pre-process priorities
		// Higher priority layers must have higher layer-sprite priorities
		// N.B. If this is not the case, masking effects may occur (not emulated)
#if 0
		// Raise sprite priorities of top layers if needed
		INT32 nHighPrio = 0;
		for (INT32 i = 0; i < 4; i++) {
			if (Draw[nSlice][i] > 0) {
				if (Prio[nSlice][Draw[nSlice][i]] < nHighPrio) {
					Prio[nSlice][Draw[nSlice][i]] = nHighPrio;
				} else {
					nHighPrio = Prio[nSlice][Draw[nSlice][i]];
				}
			}
		}
#else
		// Lower sprite priorities of bottom layers if needed
		INT32 nHighPrio = 9999;
		for (INT32 i = 3; i >= 0; i--) {
			if (Draw[nSlice][i] > 0) {
				if (Prio[nSlice][Draw[nSlice][i]] > nHighPrio) {
					Prio[nSlice][Draw[nSlice][i]] = nHighPrio;
				} else {
					nHighPrio = Prio[nSlice][Draw[nSlice][i]];
				}
			}
		}
#endif
		nSlice++;
	} while (nSlice < MAX_RASTER && nRasterline[nSlice]);

	INT32 nPrevPrio = -1;
	for (INT32 nCurrPrio = 0; nCurrPrio < 8; nCurrPrio++) {

		nSlice = 0;
		do {
			for (INT32 i = 0; i < 4; i++) {
				if ((Draw[nSlice][i] >= 0) && Prio[nSlice][Draw[nSlice][i]] == nCurrPrio) {

					// Render sprites between the previous layer and this one
					if ((nDrawMask[0] & 1) && (nPrevPrio < nCurrPrio)) {
						CpsObjDrawDoX(nPrevPrio + 1, nCurrPrio);
						nPrevPrio = nCurrPrio;
					}

					nStartline = nRasterline[nSlice];
					nEndline = nRasterline[nSlice + 1];
					if (!nEndline) {
						nEndline = nCpsScreenHeight;
					}

					// Render layer
					switch (Draw[nSlice][i]) {
						case 1:
							if (nDrawMask[nSlice] & 2) {
								DrawScroll1(nSlice);
							}
							break;
						case 2:
							if (nDrawMask[nSlice] & 4) {
								DrawScroll2Init(nSlice);
								DrawScroll2Do();
								DrawScroll2Exit();
							}
							break;
						case 3:
							if (nDrawMask[nSlice] & 8) {
								DrawScroll3(nSlice);
							}
							break;
					}
				}
			}
			nSlice++;
		}  while (nSlice < MAX_RASTER && nRasterline[nSlice]);
	}

	// Render highest priority sprites
	if ((nDrawMask[0] & 1) && (nPrevPrio < 7)) {
		CpsObjDrawDoX(nPrevPrio + 1, 7);
	}
}

void CpsClearScreen()
{
	if (Cps == 1) {
		switch (nBurnBpp) {
			case 4: {
				UINT32* pClear = (UINT32*)pBurnDraw;
				UINT32 nColour = (fFakeDip & 1) ? 0 : CpsPal[0xbff ^ 15];
				for (INT32 i = 0; i < nCpsScreenWidth * nCpsScreenHeight / 8; i++) {
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
				}
				break;
			}

			case 3: {
				UINT8* pClear = pBurnDraw;
				UINT8 r = (CpsPal[0xbff ^ 15] >> 0) & 0xFF;
				UINT8 g = (CpsPal[0xbff ^ 15] >> 8) & 0xFF;
				UINT8 b = (CpsPal[0xbff ^ 15] >> 16) & 0xFF;
				if (fFakeDip & 1) r = g = b = 0;

				for (INT32 i = 0; i < nCpsScreenWidth * nCpsScreenHeight; i++) {
					*pClear++ = r;
					*pClear++ = g;
					*pClear++ = b;
				}
				break;
			}

			case 2: {
				UINT32* pClear = (UINT32*)pBurnDraw;
				UINT32 nColour = CpsPal[0xbff ^ 15] | CpsPal[0xbff ^ 15] << 16;
				if (fFakeDip & 1) nColour = 0;

				for (INT32 i = 0; i < nCpsScreenWidth * nCpsScreenHeight / 16; i++) {
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
					*pClear++ = nColour;
				}
				break;
			}
		}
	} else {
		memset(pBurnDraw, 0, nCpsScreenWidth * nCpsScreenHeight * nBurnBpp);
	}
}

static void DoDraw(INT32 Recalc)
{
	CtvReady();								// Point to correct tile drawing functions

	// xmvsf3v3: a state load restores the effective palette itself; rereading palette RAM would lose it
	if (!CpsPalConsumeRestoredCache()) {
		if (CpsRecalcPal || bCpsUpdatePalEveryFrame) GetPalette(0, 6);
		if (Recalc || bCpsUpdatePalEveryFrame) CpsPalUpdate(CpsSavePal);		// recalc whole palette if needed
	}

	CpsClearScreen();

	CpsLayersDoX();
}

// STAGE 44: donor-only, opt-in native CPS-2 layer capture.
// Captures rendered scroll layers, original composite and raw sprite-list metadata.
// NO modifications to the source game's emulation or the live XMVSF renderer.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <cstdint>

extern void XM44WriteBufferedSprites(FILE*, int);
extern void XM47ResetCapturedTiles();
extern void XM47WriteSpriteTiles(FILE*);
static bool xm44Initialised = false;
static bool xm44Enabled = false;
static bool xm44Capturing = false;
static bool xm44Done = false;
static int xm44Sample = 0;
static int xm44RawFrame = 0;
static int xm44Limit = 180;
static int xm44Step = 1;
static std::string xm44Dir;
static FILE* xm44Index = NULL;
static FILE* xm44Sprites = NULL;
static FILE* xm47Tiles = NULL;
static FILE* xm47Palettes = NULL;

static std::string xm44Path(const char* name) {
    return xm44Dir + "/" + name;
}
static bool xm44WriteBytes(const std::string& name, const unsigned char* data, size_t size) {
    FILE* f = std::fopen(xm44Path(name.c_str()).c_str(), "wb");
    if (!f) { std::fprintf(stderr,"XM44: WRITE_FAILED %s\n",name.c_str()); return false; }
    bool ok = std::fwrite(data, 1, size, f) == size;
    std::fclose(f);
    return ok;
}
static uint64_t xm44Hash(const std::vector<unsigned char>& data) {
    uint64_t h = UINT64_C(14695981039346656037);
    for (unsigned char c: data) { h ^= c; h *= UINT64_C(1099511628211); }
    return h;
}
static void xm44Init() {
    if (xm44Initialised) return;
    xm44Initialised = true;
    const char* enabled = std::getenv("XM44_CAPTURE");
    if (!enabled || std::strcmp(enabled,"1") != 0 || Cps != 2) return;
    const char* driver = BurnDrvGetTextA(DRV_NAME);
    // Donor-only: never capture normal XMVSF play.
    if (!driver || std::strcmp(driver,"mvscur1") != 0) return;
    const char* dir = std::getenv("XM44_CAPTURE_DIR");
    if (!dir || !*dir) {
        std::fprintf(stderr,"XM44: set XM44_CAPTURE_DIR to an existing directory\n");
        return;
    }
    xm44Dir = dir;
    const char* max = std::getenv("XM44_FRAMES");
    if (max && *max) xm44Limit = std::atoi(max);
    if (xm44Limit < 1 || xm44Limit > 1000) xm44Limit = 180;
    const char* step = std::getenv("XM44_STEP");
    if (step && *step) xm44Step = std::atoi(step);
    if (xm44Step < 1 || xm44Step > 30) xm44Step = 1;
    if (nBurnBpp != 4) {
        std::fprintf(stderr,"XM44: NEEDS_32_BIT_VIDEO nBurnBpp=%d\n", nBurnBpp);
        return;
    }
    xm44Enabled = true;
    std::fprintf(stderr,"XM44: ARMED donor=mvscur1 dir=%s max=%d step=%d\n",xm44Dir.c_str(),xm44Limit,xm44Step);
}
static void xm44Close() {
    if (xm44Index) { std::fclose(xm44Index); xm44Index = NULL; }
    if (xm44Sprites) { std::fclose(xm44Sprites); xm44Sprites = NULL; }
    if (xm47Tiles) { std::fclose(xm47Tiles); xm47Tiles = NULL; }
    if (xm47Palettes) { std::fclose(xm47Palettes); xm47Palettes = NULL; }
}
// Stage 45: render with CPS2's normal raster-sliced, priority-ordered layer engine.
// layer 0 exports the complete background composite (all three scrolls, no sprites).
// layers 1-3 isolate each scroll but still honor its raster slices. All uses of the
// global drawing-layer mask are restored before normal game rendering resumes.
static void xm44DrawBackground(int layer) {
    const INT32 savedMask = nBurnLayer;
    nBurnLayer = (layer == 0) ? 0x0E : (1 << layer);
    Cps2Layers();
    nBurnLayer = savedMask;
}
// Render twice over distinct colors. A pixel unchanged between the two passes
// was written by the source layer; unchanged clear pixels become alpha zero.
// This preserves real black scenery pixels (single-color chroma keys cannot).
static bool xm44RenderLayer(int layer, std::vector<unsigned char>& rgba) {
    const int w=nCpsScreenWidth, h=nCpsScreenHeight;
    if (!pBurnDraw || w<=0 || h<=0 || nBurnPitch<w*4) return false;
    std::vector<unsigned char> black((size_t)w*h*4), white((size_t)w*h*4);
    unsigned char* outputs[2]={black.data(),white.data()};
    const unsigned char fills[2]={0x17,0xE9};
    for(int pass=0; pass<2; ++pass) {
        for(int y=0; y<h; ++y) {
            unsigned char* dest=pBurnDraw+(size_t)y*nBurnPitch;
            for (int x=0;x<w;++x) {
                dest[x*4+0] = fills[pass];
                dest[x*4+1] = fills[pass];
                dest[x*4+2] = fills[pass];
                dest[x*4+3] = 0;
            }
        }
        xm44DrawBackground(layer);
        for(int y=0; y<h; ++y)
            std::memcpy(outputs[pass]+(size_t)y*w*4,pBurnDraw+(size_t)y*nBurnPitch,(size_t)w*4);
    }
    rgba.resize((size_t)w*h*4);
    for(size_t i=0; i<(size_t)w*h; ++i) {
        const unsigned char* a=&black[i*4];
        const unsigned char* b=&white[i*4];
        bool painted = a[0]==b[0] && a[1]==b[1] && a[2]==b[2];
        rgba[i*4+0]=a[2]; rgba[i*4+1]=a[1]; rgba[i*4+2]=a[0]; rgba[i*4+3]=painted?255:0;
    }
    return true;
}
static void xm44CaptureAfterDraw() {
    xm44Init();
    if (!xm44Enabled || xm44Done) return;
    if (!xm44Capturing) {
        FILE* go = std::fopen(xm44Path("START.flag").c_str(),"rb");
        if (!go) return;
        std::fclose(go);
        xm44Index = std::fopen(xm44Path("layers.tsv").c_str(),"wb");
        xm44Sprites = std::fopen(xm44Path("sprites.tsv").c_str(),"wb");
        xm47Tiles = std::fopen(xm44Path("tiles.bin").c_str(),"wb");
        xm47Palettes = std::fopen(xm44Path("palettes.bin").c_str(),"wb");
        if (!xm44Index || !xm44Sprites || !xm47Tiles || !xm47Palettes) {
            std::fprintf(stderr,"XM44: FAILED_TO_OPEN_EXPORTS dir=%s\n",xm44Dir.c_str());
            xm44Close(); xm44Enabled=false; return;
        }
        std::fprintf(xm44Index,"sample\temulated_frame\tlayer\tfile\tfnv64\twidth\theight\tscroll_x\tscroll_y\n");
        std::fprintf(xm44Sprites,"sample\tobject_index\tx\ty\ttile\tattributes\tpriority\tpalette\twidth_tiles\theight_tiles\n");
        XM47ResetCapturedTiles();
        xm44Capturing=true;
        std::fprintf(stderr,"XM44: CAPTURE_STARTED %s\n", xm44Dir.c_str());
    }
    ++xm44RawFrame;
    if ((xm44RawFrame-1)%xm44Step) return;
    const int w=nCpsScreenWidth,h=nCpsScreenHeight;
    if (!pBurnDraw || nBurnBpp != 4 || w<1 || h<1 || nBurnPitch<w*4) return;
    // Copy row by row, as pitch need not be tightly packed.
    std::vector<unsigned char> original((size_t)h*nBurnPitch);
    std::memcpy(original.data(),pBurnDraw,original.size());
    int oldStart=nStartline,oldEnd=nEndline,oldBg=nBgHi;
    nStartline=0; nEndline=h; nBgHi=0;
    // l0 = the CPS2-composited scenery, already ordered and raster-correct.
    // l1..l3 = isolated scrolling layers, for later map/animation extraction.
    for(int layer=0;layer<=3;++layer) {
        std::vector<unsigned char> rgba;
        if(!xm44RenderLayer(layer,rgba))continue;
        const uint64_t hash=xm44Hash(rgba);
        char filename[80]; std::snprintf(filename,sizeof(filename),"l%d_%06d.rgba",layer,xm44Sample);
        if (!xm44WriteBytes(filename,rgba.data(),rgba.size())) continue;
        // A whole composite has no single scroll offset: -1 signals this.
        const int regX=0x0c+(layer-1)*4;
        const int regY=regX+2;
        const int sx=(layer==0) ? -1 : BURN_ENDIAN_SWAP_INT16(*((UINT16*)(CpsSaveReg[0]+regX)));
        const int sy=(layer==0) ? -1 : BURN_ENDIAN_SWAP_INT16(*((UINT16*)(CpsSaveReg[0]+regY)));
        std::fprintf(xm44Index,"%d\t%d\t%d\t%s\t%016llx\t%d\t%d\t%d\t%d\n",xm44Sample,GetCurrentFrame(),layer,filename,(unsigned long long)hash,w,h,sx,sy);
    }
    nStartline=oldStart; nEndline=oldEnd; nBgHi=oldBg;
    // Restore original gameplay output BEFORE returning from CpsDraw.
    std::memcpy(pBurnDraw,original.data(),original.size());
    XM44WriteBufferedSprites(xm44Sprites,xm44Sample);
    // One 2052-byte palette record per captured frame: UINT32 sample ID,
    // 512 UINT32 native BurnHighCol colors, in CPS2 sprite-palette order.
    const UINT32 paletteSample = (UINT32)xm44Sample;
    if (CpsPal && xm47Palettes) {
        std::fwrite(&paletteSample,sizeof(paletteSample),1,xm47Palettes);
        std::fwrite(CpsPal,sizeof(UINT32),512,xm47Palettes);
    }
    XM47WriteSpriteTiles(xm47Tiles);
    std::fflush(xm44Index);std::fflush(xm44Sprites);
    if (xm47Tiles) std::fflush(xm47Tiles);
    if (xm47Palettes) std::fflush(xm47Palettes);
    ++xm44Sample;
    if (xm44Sample >= xm44Limit) {
        xm44Close(); xm44Done=true;
        FILE* marker = std::fopen(xm44Path("CAPTURE_COMPLETE.txt").c_str(),"wb");
        if (marker) { std::fprintf(marker,"samples=%d\n",xm44Sample); std::fclose(marker); }
        std::fprintf(stderr,"XM44: CAPTURE_COMPLETE samples=%d dir=%s\n",xm44Sample,xm44Dir.c_str());
    }
}

#include "../../../../../../cps2_extractor/cps2_capture.h"

bool CPS2ExtractToggle(){return cps2_extract::toggle();}
void CPS2ExtractStop(){cps2_extract::stop();}
void CPS2ExtractFrame(bool drawn){cps2_extract::capture(drawn);}

INT32 CpsDraw()
{
	DoDraw(CpsRecalcPal);
	xm44CaptureAfterDraw();


	CpsRecalcPal = 0;
	return 0;
}

INT32 CpsRedraw()
{
	DoDraw(1);

	CpsRecalcPal = 0;
	return 0;
}

