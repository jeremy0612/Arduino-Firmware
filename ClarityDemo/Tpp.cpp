#include "tpp.h"
#include "soloma.h"
//#include <Fonts/FreeSans9pt7b.h>
//#include <Fonts/FreeSans12pt7b.h>
//#include <Fonts/FreeSerif12pt7b.h>
//#include <Fonts/FreeMono12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <FreeDefaultFonts.h>

#define H11 22  //
#define H13 25  //

#define BUTTON_R    9 //button radius
#define PWR_BUTT_R  15 //Power button radius, default 17
#define MAXPDMGAIN  900
#define MINPDMGAIN  100
#define PDMGAINSTEP 100

extern int volumeValue;
extern uint32_t ms;

//int dispx, dispy, text_y_center; // swapxy;

uint32_t rx[8], ry[8];
int32_t clx, crx, cty, cby;
int dispx, dispy, text_y_center, swapxy;
uint32_t calx, caly, cals;
int px, py;
bool waitTpRelease = false;
int OpMode, pb_cnt;
uint32_t wavDuration, pb_ms;

int XP = 7, YP = A2, XM = A1, YM = 6;  //next common configuration

//bool audioLive = true; //

bool Live = OFF;
bool SonomaOpMode = BYP; //
int pdmGain = 200;

//#define ProgressBarDuration 60   //Max 110 sec
#define TouchScreen TouchScreen_kbv
#define TSPoint     TSPoint_kbv
TouchScreen ts(XP, YP, XM, YM, 300);   //re-initialised after diagnose
TSPoint tp;                            //global point


struct butt_s
{
  int x;
  int y;
  int l;
  int h;
  butt_t code;
} ;

butt_s butt_loc[] =  {{148, 3, 240-150, 54, buttPower},
                      {0, 64, 120, 64, buttLive},
                      {120, 64, 120, 64, buttMode},
                      {0, 65*2+2, 76, 64, buttMinus},
                      {240-72-2, 65*2+2, 76, 64, buttPlus},
                      {2, CtrlButton_y+4, 76, 56, buttStop},
                      {2+80, CtrlButton_y+4,76, 56, buttPlay},
                      {2+80*2, CtrlButton_y+4,76, 56, buttRec}};


void buttomOp(butt_t b)
{
  
  Serial.print("Press : "); Serial.println(b);

  switch(OpMode)
  {
    case POWER_OFF:
      powerOffOp(b);
      break;

    case POWER_ON:
      powerOnOp(b);
      break;

    case PLAYING_WAV:
      playingWavOp(b);
      break;

    case RECORDING_WAV:
      recordingWavOp(b);
      break;

    case USB_STREAMING:
      usbStreamingOp(b);
      break;

    case IDLE:
      break;
  } 
  Serial.print("OpMode : "); Serial.println(OpMode);
}                      

void recordingWavOp(butt_t b)
{
  switch(b)
  {
    case buttLive:
      toggleLive();
      break;

    case buttMode:
      toggleSonomaOpMode();
      break;
    
    case buttMinus:
      //if(SonomaOpMode == ENC)
        pdmGainMinusOp();
      break;

    case buttPlus:
      //if(SonomaOpMode == ENC)
        pdmGainPlusOp();
      break;

    case buttStop:
      stopWavRecording();
      OpMode = POWER_ON;
      break;  
  }

}

void powerOnOp(butt_t b)
{
  switch(b)
  {
    case buttPower:
      Mute();
      stopI2STxRx();
      showPowerOffScreen();
      OpMode = POWER_OFF;
      break;

    case buttLive:
      toggleLive();
      break;

    case buttMode:
      toggleSonomaOpMode();
      break;
    
    case buttMinus:
      //if(SonomaOpMode == ENC)
        pdmGainMinusOp();
      break;

    case buttPlus:
      //if(SonomaOpMode == ENC)
        pdmGainPlusOp();
      break;

    case buttStop:
      break;

    case buttPlay:
      stopI2STxRx();  //Stop 48K sampling rate.

      if(Live == ON)  //Off LIVE!
        toggleLive();

      if (initPlayWav())
        OpMode = PLAYING_WAV;
      break;

    case buttRec:
      // Start USB streaming instead of SD recording
      // To record to SD, user can use a different button combination or mode
      if (initUSBStreaming())
        OpMode = USB_STREAMING;
      else {
        // Fallback to SD recording if USB streaming fails
        if (initRecordWav() == false)
          OpMode = WAV_FILE_FAIL;
        else
          OpMode = RECORDING_WAV;
      }
      break;   
  }
}

void powerOffOp(butt_t b)
{
  if (b == buttPower)
  {
    Live = OFF; SonomaOpMode = BYP; //Set to default
    showPowerOnScreen();
    BeginSoloma();
    initI2STxRx48k();
    OpMode = POWER_ON;
  }
}

void playingWavOp(butt_t b)
{
  if (b == buttStop)
  {
    stopWavPlaying();
    OpMode = POWER_ON;
  }
}

void usbStreamingOp(butt_t b)
{
  switch(b)
  {
    case buttLive:
      toggleLive();
      break;

    case buttMode:
      toggleSonomaOpMode();
      break;
    
    case buttMinus:
      pdmGainMinusOp();
      break;

    case buttPlus:
      pdmGainPlusOp();
      break;

    case buttStop:
      stopUSBStreaming();
      OpMode = POWER_ON;
      break;
      
    default:
      break;
  }
}

void dispPdmGainVal()
{
  char buf[10];
  int c;

  tft.fillRect((240-72)/2-2, (64*2)+47-25, 75, 26, WHITE);

  sprintf(buf, "x%d", pdmGain);
  //if(SonomaOpMode == ENC)
  //  c = TFT_NAVY;
  //else
  //  c = TFT_LIGHTGREY;
  //showmsgXY((240-72)/2-2, (64*2)+47, 1, &FreeSansBold18pt7b, buf, c);
  showmsgXY((240-72)/2-2, (64*2)+47, 1, &FreeSansBold18pt7b, buf, BLACK);
}

void pdmGainMinusOp()
{
  if (pdmGain > MINPDMGAIN)
    pdmGain -= PDMGAINSTEP;
  dispPdmGainVal();

  //writeSonomaGain();
  //ReadSoloma(RegPDMCtlGain);
  BeginSoloma();
}

void pdmGainPlusOp()
{
  if (pdmGain < MAXPDMGAIN)
    pdmGain += PDMGAINSTEP;
  dispPdmGainVal();

  //writeSonomaGain();
  //ReadSoloma(RegPDMCtlGain);
  BeginSoloma();
}

void toggleLive()
{
  Live = !Live;

  if (Live)
    UnMute();
  else
    Mute();

  dispLiveState();
}

void dispLiveState()
{
  if(Live)
    showmsgXY((118-75)/2, 45+(64*1), 1, &FreeSansBold18pt7b, "LIVE", BLACK); 
  else
    showmsgXY((118-75)/2, 45+(64*1), 1, &FreeSansBold18pt7b, "LIVE", TFT_LIGHTGREY);
}

void toggleSonomaOpMode()
{
  //SonomaOpMode = !SonomaOpMode;

  if (SonomaOpMode == OpModeENC)
    SonomaOpMode = OpModeBYP;
  else
    SonomaOpMode = OpModeENC;

  dispSonomaOpModeState();
  dispPdmGainVal(); //grey Gain value if BYP

  //if(Live == ON)
  //  Mute();   //Mute it temperary

  //writeSonomaOpMode();
  //ReadSoloma(RegOpMode);
  BeginSoloma();

  if(Live == ON)
  {
    delay(100);
    UnMute();  //Resume.
  }
}

void dispSonomaOpModeState()
{
  tft.fillRect(118+4+(118-72)/2+1, 65+19, 72, 33, WHITE);
  if(SonomaOpMode)
    showmsgXY(118+4+(118-72)/2, 45+(64*1), 1, &FreeSansBold18pt7b, "ENC", TFT_NAVY); 
  else
    showmsgXY(118+4+(118-72)/2, 45+(64*1), 1, &FreeSansBold18pt7b, "BYP", BLACK); 
}



butt_t GetButtom()
{
    butt_t buttomCode = buttNone;
    int i;

    if(waitTpRelease)
    {
      if(ISPRESSED() == Released)
        waitTpRelease = false;
      else
        return buttNone;
    }

    if(readCoordinates() == false) 
      return buttNone;
    
    //drawCrossHair(px, py, GRAY_DONE);

    for (i = 0 ; i < 8; i++)
    {
      if (px >= butt_loc[i].x && px <= (butt_loc[i].x + butt_loc[i].l))
      {
        if (py >= butt_loc[i].y && py <= (butt_loc[i].y + butt_loc[i].h))
          return butt_loc[i].code;
      }
    }
    return buttNone;
}

uint16_t readID(void) {
    uint16_t ID = tft.readID();
    if (ID == 0xD3D3) ID = 0x9486;
    return ID;
}

void tpSetup()
{
    char buf[40];
    uint16_t ID = readID();

    //tft.setRotation(TOUCH_ORIENTATION);
    dispx = tft.width();
    dispy = tft.height();
    text_y_center = (dispy / 2) - 6;
    sprintf(buf, "ID = 0x%04x", ID);
    Serial.println(buf);
    //startup();
}

bool readCoordinates()
{
    int iter = 5000;
    int failcount = 0;
    int cnt = 0;
    uint32_t tx = 0;
    uint32_t ty = 0;
    uint32_t tz = 0;
    bool OK = false;

    uint32_t cx, cy, cz;

    while (OK == false)
    {
        //centerprint("*  PRESS  *", text_y_center);
        if (ISPRESSED() != Pressed) 
        {
          return false;
        }
        //centerprint("*  HOLD!  *", text_y_center);

        waitTpRelease = true;

        cnt = 0;
        iter = 200; //400;
        do
        {
            readResistiveTouch();
            if (tp.z > 200)  //.kbv
            {
                tx += tp.x;
                ty += tp.y;
                tz += tp.z;
                cnt++;
            }
            else
                failcount++;
        } while ((cnt < iter) && (failcount < 50)); //(failcount < 10000)
        if (cnt >= iter)
        {
            OK = true;
        }
        else
        {
            tx = 0;
            ty = 0;
            tz = 0;
            cnt = 0;
        }
        //if (failcount >= 10000)
        //    return false;
    }

    cx = tx / iter;
    cy = ty / iter;
    cz = tz / iter;

    py = map(cx, 111, 867, 0, 320); px = map(cy, 887, 199, 0, 240); //for TP that is marked with B1 and F8.

    return true;
}

TpIsPressed_t ISPRESSED(void)
{
    // .kbv this was too sensitive !!
    // now touch has to be stable for 50ms
    static int count = 0;
    static uint32_t ms;

    static uint8_t state, oldstate;

    if((millis() - ms) < 5)
      return Debound;

    ms = millis();

    //while (count < 10) {
        readResistiveTouch();
        state = tp.z > 200;     //ADJUST THIS VALUE TO SUIT YOUR SCREEN e.g. 20 ... 250

        if (state == oldstate) 
          count++;
        else 
          count = 0;

        oldstate = state;
        //delay(5);
    //}

    if (count < 10)
      return Debound;

    count = 0;
    //digitalWrite(H13, !digitalRead(H13));
    //digitalWrite(H11, oldstate);
    return (oldstate ? Pressed:Released);
}

void readResistiveTouch(void)
{
    tp = ts.getPoint();
    pinMode(YP, OUTPUT);      //restore shared pins
    pinMode(XM, OUTPUT);
    //digitalWrite(YP, HIGH);  //because TFT control pins
    //digitalWrite(XM, HIGH);
    //    Serial.println("tp.x=" + String(tp.x) + ", tp.y=" + String(tp.y) + ", tp.z =" + String(tp.z));
}

/*
void drawCrossHair(int x, int y, uint16_t color)
{
    tft.drawRect(x - 10, y - 10, 20, 20, color);
    tft.drawLine(x - 5, y, x + 5, y, color);
    tft.drawLine(x, y - 5, x, y + 5, color);
}*/

void initProgressbar()
{
  tft.fillRoundRect(2, (ProgressBar_y+44)-14,240-4, 28, 14, TFT_LIGHTGREY);
  if(wavDuration)
    tft.fillRoundRect(2+14-6, (ProgressBar_y+44)-6, wavDuration*2-1, 12, 6, WHITE);

  pb_ms = millis();
  pb_cnt = 0;
}

void updateProgressBar()
{
  //uint32_t ms = millis();
  static int h, c;

  //tft.fillRoundRect(2+14-6, (ProgressBar_y+44)-6, WavDuration*2, 12, 6, WHITE);

  if ( ((millis() - pb_ms) > 500) && pb_cnt <= (wavDuration*2))
  {
    pb_ms = millis();

    //while(1);
    //digitalWrite(H11, HIGH);
    if (pb_cnt <= 4)
      h = pb_cnt + 2;
    else
    {
      if (pb_cnt >= (wavDuration*2 - 5))
        h = wavDuration*2 - pb_cnt; // + 1;
      else
        h = 6;
    }

    if(OpMode == PLAYING_WAV)
      c = TFT_NAVY;

    if(OpMode == RECORDING_WAV)
      c = RED;

    tft.drawFastVLine((2+14-6)+pb_cnt, (ProgressBar_y+44)-h, h*2, c);

    pb_cnt++;
  }
  //delay(1000); 
  //while(1);
}

void changeProgressBarGrey()
{
  tft.fillRoundRect(2+14-6, (ProgressBar_y+44)-6, pb_cnt+5, 12, 6, TFT_DARKGREY);
}

void showPowerOffScreen()
{
  //tft.fillRect(0,65*4,240, 63, BLACK); delay(80);
  //tft.fillRect(0,65*3,240, 63, BLACK); delay(60);
  tft.fillRect(0,CtrlButton_y-38,240, 320-CtrlButton_y+38, BLACK); delay(40);
  tft.fillRect(0,65*2,240, 65, BLACK); delay(20);
  tft.fillRect(0,65,240, 65, BLACK); delay(10);

  tft.fillRect(0,65,240,320, BLACK);
  delay(100);
  //tft.fillRoundRect(150,5, 240-150, 50, 15, TFT_DARKGREY);
  tft.fillRoundRect(148,3, 240-150, 54, PWR_BUTT_R, TFT_DARKGREY);
  //showmsgXY(146+10, 40, 1, &FreeSansBold18pt7b, "OFF", WHITE);
  showmsgXY(146+20, 40, 1, &FreeSansBold18pt7b, "ON", WHITE);
}

void showPowerOnScreen()
{
  //tft.fillRoundRect(150,5, 240-150, 50, 15, TFT_DARKGREEN);
  tft.fillRoundRect(148,3, 240-150, 54, PWR_BUTT_R, PIMIC_ORANGE);
  //showmsgXY(146+20, 40, 1, &FreeSansBold18pt7b, "ON", WHITE); 
  showmsgXY(146+10, 40, 1, &FreeSansBold18pt7b, "OFF", WHITE); delay(40);
  
  tft.fillRoundRect(0, 65, 118, 60, BUTTON_R, WHITE);
  dispLiveState(); delay(20);

  tft.fillRoundRect(118+4, 65, 118, 60, BUTTON_R, WHITE);
  dispSonomaOpModeState(); delay(10);

  tft.fillRoundRect(0,65*2+2,240, 62, BUTTON_R, TFT_WHITE);
  tft.fillRoundRect(2, 65*2+2+2, 72, 58, BUTTON_R, TFT_LIGHTGREY); //Gain down
  showmsgXY(2+19, (64*2)+47+12, 3, &FreeSansBold18pt7b, "-", BLACK);
  tft.fillRoundRect(240-72-2, 65*2+2+2, 72, 58, BUTTON_R, TFT_LIGHTGREY); //Gain up
  showmsgXY(240-72-2+17, (64*2)+50, 2, &FreeSansBold18pt7b, "+", BLACK);
  //showmsgXY((240-72)/2-2, (64*2)+47, 1, &FreeSansBold18pt7b, "x500", BLACK); 
  dispPdmGainVal(); delay(10);


  //Control Section
  tft.fillRoundRect(0,CtrlButton_y-34, 240, 320-CtrlButton_y+33, BUTTON_R+3, WHITE);  //Background
  //Show the Frame of Progress bar
  initProgressbar();
  //tft.fillRoundRect(2, (ProgressBar_y+44)-14,240-4, 28, 14, TFT_LIGHTGREY);
  //tft.fillRoundRect(2+2, (ProgressBar_y+44)-12, 236-4-2, 24, 12, BLACK);

  //Show control buttoms - STOP, PLAY, REC
  tft.fillRoundRect(3, CtrlButton_y+4, 75, 55, BUTTON_R, TFT_LIGHTGREY);
  tft.fillRoundRect(2+76/2-17, (CtrlButton_y+32)-13, 30, 30, 5, WHITE); //STOP icon
  tft.fillRoundRect(2+76/2-15, (CtrlButton_y+32)-15, 30, 30, 5, BLACK); //STOP icon

  tft.fillRoundRect(2+80,CtrlButton_y+4,76, 56, BUTTON_R, TFT_LIGHTGREY);
  tft.fillTriangle(104-2, (CtrlButton_y+32)-16+2, 104-2, (CtrlButton_y+32)+16+2, 100+32-2, CtrlButton_y+32+2,WHITE);  //PLAY icon
  tft.fillTriangle(104, (CtrlButton_y+32)-16, 104, (CtrlButton_y+32)+16, 100+32, CtrlButton_y+32,TFT_BLUE);  //PLAY icon
  //tft.fillTriangle(104, (CtrlButton_y+32)-16, 104, (CtrlButton_y+32)+16, 100+32, CtrlButton_y+32,TFT_LIGHTGREY);  //PLAY icon

  tft.fillRoundRect(2+80*2, CtrlButton_y+4, 75, 56, BUTTON_R, TFT_LIGHTGREY);
  //tft.fillCircle(200, CtrlButton_y+32, 17, WHITE);
  tft.fillCircle(200-2, CtrlButton_y+32+2, 16, WHITE);
  tft.fillCircle(200, CtrlButton_y+32, 16, RED);  //REC icon
  //tft.fillCircle(200, CtrlButton_y+32, 16, TFT_LIGHTGREY);  //REC icon
}

void showStartUpScreen()
{
  tft.fillScreen(BLACK);

  showmsgXY(0, 20, 1, &FreeSansBold9pt7b, "PIMIC.ai", WHITE);
  showmsgXY(0, 40, 1, &FreeSansBold9pt7b, CLARITY_DEMO_VERSION, WHITE);
  delay(3000);
}


void showClarityHeading()
{
  //Show Clarity Logo
  tft.fillScreen(BLACK);
  tft.fillRect(0,0, 170, 60, TFT_NAVY);
  showmsgXY(5, 40, 1, &FreeSansBold18pt7b, "Clarity", WHITE);
  showmsgXY(112, 28, 1, &FreeSansBold9pt7b, "TM", WHITE);

  tft.fillRoundRect(144,0, 50, 60, PWR_BUTT_R+3, BLACK);
  tft.fillRoundRect(148,3, 240-150, 54, PWR_BUTT_R, TFT_DARKGREY);
  //showmsgXY(146+10, 40, 1, &FreeSansBold18pt7b, "OFF", WHITE);
  showmsgXY(146+20, 40, 1, &FreeSansBold18pt7b, "ON", WHITE);
}
                               
void showmsgXY(int x, int y, int sz, const GFXfont *f, const char *msg, int color)
{
    //int16_t x1, y1;
    //uint16_t wid, ht;
    //tft.drawFastHLine(0, y, tft.width(), WHITE);
    tft.setFont(f);
    tft.setCursor(x, y);
    tft.setTextColor(color);
    tft.setTextSize(sz);
    tft.print(msg);
    //delay(100);
}
void getVolume()
{
  int i;

  if((millis() - ms) > 500)
  {
    ms = millis();
    i = analogRead(VRPin); //ignore 1st read.

    i = analogRead(VRPin);
    i += analogRead(VRPin);
    i += analogRead(VRPin);

    i /=3 ; //Get the mean.

    if (abs(volumeValue - i) > 10)  //To avoid volumn having serious floating.
    {
      //volumeValue = MAXVOLUME - i;
      volumeValue = i;
    }
    //Serial.print("VR = ");
    //Serial.println(volumeValue, HEX);
  }
}

void dispErrMsgAndHalt(char *msg)
{
  Serial.println(msg);

  tft.fillScreen(RED);
  showmsgXY(0, 20, 1, &FreeSmallFont, msg, WHITE);
  //stopI2STxRx();
  while(1);
}