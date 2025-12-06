#ifndef _TPP_H
#define _TPP_H


#define CLARITY_DEMO_VERSION  "Clarity, build 04102215"

#define VRPin     A11
#define MAXVOLUME             1024
#define MINVOLUME             16

#define PORTRAIT  0
#define LANDSCAPE 1
#define USE_XPT2046   0
#define USE_LOCAL_KBV 1

#define TOUCH_ORIENTATION    PORTRAIT //LANDSCAPE

#define BLACK     0x0000
#define BLUE      0x001F
#define DARK_BLUE 0x08b1
#define GREEN     0x07E0
#define GREY      0x8410
#define RED       0xF800
#define WHITE     0xFFFF
#define PIMIC_ORANGE  0xFB40

#define ON  1
#define OFF 0
#define ENC 1
#define BYP 0

//#define GRAY  0x2408        //un-highlighted cross-hair
#define GRAY      BLUE     //idle cross-hair colour
#define GRAY_DONE RED      //finished cross-hair

#define ProgressBar_y (65*3)
#define CtrlButton_y (320 - 64)


#include "TouchScreen_kbv.h"
#include <MCUFRIEND_kbv.h>
#include "Arduino.h"
#include "stdint.h"


extern MCUFRIEND_kbv tft;
//extern uint8_t OpMode;
//extern bool waitTpRelease


typedef enum
{
  POWER_OFF,
  POWER_ON,
  SD_FAIL,
  WAV_FILE_FAIL,
  INIT_REC_WAV,
  RECORDING_WAV,
  RECORD_END,
  INIT_PLAY_WAV,
  PLAYING_WAV,
  PLAY_END,
  USB_STREAMING,
  IDLE
} OpMode_t;

typedef enum
{
  buttPower,
  buttLive,
  buttMode,
  buttMinus,
  buttPlus,
  buttStop,
  buttPlay,
  buttRec,
  buttNone
} butt_t;

typedef enum
{
  Released,
  Pressed,
  Debound
} TpIsPressed_t;


void tpSetup();
bool readCoordinates();
TpIsPressed_t ISPRESSED(void);
void readResistiveTouch(void);
void drawCrossHair(int x, int y, uint16_t color);
butt_t GetButtom();
void showClarityHeading();
void showPowerOnScreen();
void showPowerOffScreen();
void showPowerOnScreen();
void showProgressBar();
void showmsgXY(int x, int y, int sz, const GFXfont *f, const char *msg, int color);
void buttomOp(butt_t b);
void getVolume();
void dispLiveState();
void toggleLive();
void toggleSonomaOpMode();
void dispSonomaOpModeState();
void pdmGainPlusOp();
void pdmGainMinusOp();
void updateProgressBar();
void initProgressbar();
void dispErrMsgAndHalt(char *msg);
void recordingWavOp(butt_t b);
void playingWavOp(butt_t b);
void usbStreamingOp(butt_t b);
void powerOffOp(butt_t b);
void powerOnOp(butt_t b);
void changeProgressBarGrey();
void showStartUpScreen();

// Clarity Demo
bool initPlayWav();
void wavPlaying();
void stopWavPlaying();

bool initRecordWav();
void wavRecording();
void stopWavRecording();

void initI2STxRx48k();
void stopI2STxRx();
void UnMute();
void Mute();

bool initUSBStreaming();
void stopUSBStreaming();
void streamAudioToUSB();

void BeginSoloma();
//void writeSonomaOpMode();
void ReadSoloma(uint8_t Addr);
//void writeSonomaGain();


#endif