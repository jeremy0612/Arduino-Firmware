#ifndef _SOLOMA_H
#define _SOLOMA_H

//#define PDMGAIN       200 //Default 500, Max 1023

#define NCVaddr       0x55
#define SolomaRstN    19
#define CmdReadSet    0x12
#define CmdReadClear  0xED
#define CmdWriteSet   0x10
#define CmdWriteClear 0xEF

#define RegPDMFreq    0x3
#define RegOpMode     0x5
#define RegPDMCtlGain 0x6
#define RegPDMMode    0xF

#define PDM0M768Hz    0x0   //Sampling rate = 12,000 (32bit * 2Ch)
#define PDM1M536Hz    0x1   //Sampling rate = 24,000
#define PDM2M304Hz    0x2   //Sampling rate = 36,000
#define PDM3M072Hz    0x3   //Sampling rate = 48,000
#define PDM3M240Hz    0x4   //Sampling rate = 50,625
#define PDM4M608Hz    0x5   //Sampling rate = 72,000

#define OpModeENC     0x0   
#define OpModeBYP     0x2
//
#endif