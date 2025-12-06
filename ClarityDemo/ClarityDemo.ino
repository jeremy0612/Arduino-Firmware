#include "Soloma.h"
#include "HiFi.h"
#include <Wire.h>
#include <MCUFRIEND_kbv.h>
#include <Adafruit_GFX.h>
#include <stdarg.h>
#include <string.h>

// Display logging - show debug messages on screen
#define ENABLE_DISPLAY_LOG 1

// USB Audio requires Native USB port - Serial must be disabled
// Set to 1 to enable Serial debugging (USB Audio won't work)
// Set to 0 to enable USB Audio (Serial debugging disabled)
#define ENABLE_SERIAL_DEBUG 0

// Only include USB Audio when Serial debug is disabled
#if !ENABLE_SERIAL_DEBUG
  #include "USBAudioInput.h"
  #include "sam.h"  // For UOTGHS register access
#endif

// Display object
MCUFRIEND_kbv tft;

// Display logging variables
#define DISPLAY_LOG_MAX_LINES 12
#define DISPLAY_LOG_LINE_HEIGHT 26
#define DISPLAY_LOG_START_Y 0
uint8_t display_log_line = 0;

// Color definitions
#define BLACK     0x0000
#define WHITE     0xFFFF
#define GREEN     0x07E0
#define RED       0xF800
#define BLUE      0x001F
#define YELLOW    0xFFE0
#define DARK_GREEN 0x03E0

// Display logging functions
void initDisplay() {
  tft.reset();
  uint16_t identifier = tft.readID();
  if (identifier == 0xD3D3) identifier = 0x9486;
  if (identifier == 0) identifier = 0x9341; // Default fallback
  tft.begin(identifier);
  tft.setRotation(0); // Portrait mode
  tft.fillScreen(BLACK);
  tft.setTextColor(WHITE);
  tft.setTextSize(2);
  display_log_line = 0;
}

void displayLogPrint(const char* text) {
  if (!ENABLE_DISPLAY_LOG) return;
  
  // Clear line area
  int y = DISPLAY_LOG_START_Y + (display_log_line * DISPLAY_LOG_LINE_HEIGHT);
  tft.fillRect(0, y, tft.width(), DISPLAY_LOG_LINE_HEIGHT, BLACK);
  
  // Print text (truncate if too long to fit on screen)
  tft.setCursor(5, y + 5);
  tft.setTextColor(WHITE);
  tft.setTextSize(2);
  
  // Calculate max characters that fit (approximately 15 chars at size 2)
  int maxChars = 15;
  char displayText[16];
  strncpy(displayText, text, maxChars);
  displayText[maxChars] = '\0';
  tft.print(displayText);
  
  // Move to next line (with wrap)
  display_log_line++;
  if (display_log_line >= DISPLAY_LOG_MAX_LINES) {
    // Scroll: redraw all lines shifted up
    display_log_line = DISPLAY_LOG_MAX_LINES - 1;
    // For simplicity, just clear last line - scrolling can be added later if needed
  }
}

void displayLogPrintln(const char* text) {
  displayLogPrint(text);
  // Already moves to next line in displayLogPrint
}

// Helper function to convert arguments to String for display logging
String displayLogFormat(const char* format, ...) {
  char buffer[64];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  return String(buffer);
}

// Helper macros for display logging
#define DISPLAY_LOG_PRINT(...) \
  do { \
    if (ENABLE_DISPLAY_LOG) { \
      String _log_str; \
      _log_str += String(__VA_ARGS__); \
      displayLogPrint(_log_str.c_str()); \
    } \
  } while(0)

#define DISPLAY_LOG_PRINTLN(...) \
  do { \
    if (ENABLE_DISPLAY_LOG) { \
      String _log_str; \
      _log_str += String(__VA_ARGS__); \
      displayLogPrintln(_log_str.c_str()); \
    } \
  } while(0)

// Helper macros for conditional Serial output (supports variable arguments)
#if ENABLE_SERIAL_DEBUG
  #define SERIAL_BEGIN(baud) Serial.begin(baud)
  #define SERIAL_PRINT(...) Serial.print(__VA_ARGS__)
  #define SERIAL_PRINTLN(...) Serial.println(__VA_ARGS__)
  #define SERIAL_AVAILABLE() Serial.available()
  // Non-blocking wait with timeout (wait max 3 seconds)
  #define SERIAL_WAIT() \
    { \
      uint32_t wait_start = millis(); \
      while (!Serial && (millis() - wait_start < 3000)) {} \
      if (Serial) { \
        Serial.println("\n=== Serial Debug Started ==="); \
      } \
    }
#else
  #define SERIAL_BEGIN(baud) do {} while(0)
  #define SERIAL_PRINT(...) do {} while(0)
  #define SERIAL_PRINTLN(...) do {} while(0)
  #define SERIAL_AVAILABLE() false
  #define SERIAL_WAIT() do {} while(0)
#endif

// Unified logging macros - use display by default, Serial if enabled
#if ENABLE_DISPLAY_LOG
  #define LOG_PRINT(...) DISPLAY_LOG_PRINT(__VA_ARGS__)
  #define LOG_PRINTLN(...) DISPLAY_LOG_PRINTLN(__VA_ARGS__)
#elif ENABLE_SERIAL_DEBUG
  #define LOG_PRINT(...) SERIAL_PRINT(__VA_ARGS__)
  #define LOG_PRINTLN(...) SERIAL_PRINTLN(__VA_ARGS__)
#else
  #define LOG_PRINT(...) do {} while(0)
  #define LOG_PRINTLN(...) do {} while(0)
#endif

// Sampling rate: 48kHz for USB Audio
#define samplingRate  48000

// Pin definitions
#define MUTE_CTRL   69
#define H11  22  // I2C control pin for Soloma
#define H13  25  // I2C control pin for Soloma

// Default PDM gain (used for Soloma codec)
#define pdmGain 150

// Forward declarations
void codecRxReadyInterrupt(HiFiChannelID_t);

// I2S audio data
static uint32_t rdat = 0;
static uint32_t rdat_cnt = 0;
static bool bufAccessGate = 0;
static bool ISR_RxMute = 0;

// USB Audio Input buffer system
#define USB_BUFFER_SIZE 4800*3  // 100ms @ 48kHz
volatile int16_t usbAudioBuffer[USB_BUFFER_SIZE];
volatile uint16_t usbBufferWritePos = 0;
volatile uint16_t usbBufferReadPos = 0;

// I2C communication buffer for Soloma codec
uint8_t recived[10];

void setup() {
  delay(1000); // Skip Power on reset

  // Initialize display FIRST for logging
  #if ENABLE_DISPLAY_LOG
    initDisplay();
    LOG_PRINTLN("=== PROGRAM STARTED ===");
    delay(100);
  #endif

  // Initialize Serial if enabled
  #if ENABLE_SERIAL_DEBUG
    Serial.begin(9600);
    delay(100);
    Serial.println("\n\n=== PROGRAM STARTED ===");
    Serial.println("Serial debugging is ACTIVE");
    Serial.flush();
    SERIAL_WAIT();
  #endif

  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(MUTE_CTRL, OUTPUT);
  pinMode(H11, OUTPUT);
  pinMode(H13, OUTPUT);

  LOG_PRINTLN("Pins configured");

  digitalWrite(LED_BUILTIN, LOW);
  Mute();

  LOG_PRINTLN("LED and Mute set");
  
  LOG_PRINTLN("=========================");
  LOG_PRINTLN("USB Microphone - ENC");
  LOG_PRINTLN("=========================");
  LOG_PRINTLN("Rate: 48kHz");
  LOG_PRINTLN("Initializing...");

  // Initialize HiFi library
  LOG_PRINTLN("Step 1: HiFi library...");
  HiFi.begin();
  LOG_PRINTLN("HiFi OK");
  
  // Initialize I2C for Soloma codec
  LOG_PRINTLN("Step 2: I2C...");
  Wire.begin();
  Wire.setClock(10000);
  LOG_PRINTLN("I2C OK");

  // Initialize Soloma codec in ENC mode
  LOG_PRINTLN("Step 3: Soloma codec...");
  BeginSoloma();
  LOG_PRINTLN("Soloma OK (ENC)");
  
  // Initialize I2S RX for audio capture
  LOG_PRINTLN("Step 4: I2S RX...");
  HiFi.configureRx(HIFI_AUDIO_MODE_STEREO, HIFI_CLK_MODE_USE_M_CLK, 32, samplingRate);
  HiFi.onRxReady(codecRxReadyInterrupt);
  HiFi.enableRx(true);
  LOG_PRINTLN("I2S RX enabled");

  // Initialize USB streaming
  usbBufferWritePos = 0;
  usbBufferReadPos = 0;
  bufAccessGate = 1;
  rdat_cnt = 0;
  ISR_RxMute = 0;
  
  LOG_PRINTLN("========================");
  LOG_PRINTLN("READY!");
  digitalWrite(LED_BUILTIN, HIGH); // LED on = ready
}

void loop() {
  // Only task: stream audio to USB
  streamAudioToUSB();
}

void streamAudioToUSB() {
  static uint32_t lastSendTime = 0;
  // CRITICAL FIX: At 48kHz, 1ms = 48 samples (NOT 96!)
  // 48kHz = 48,000 samples/sec = 48 samples/millisecond
  // 48 samples × 2 bytes = 96 bytes per 1ms packet
  static int16_t usbPacket[48];  // 1ms @ 48kHz = 48 samples = 96 bytes
  static uint32_t lastDebugTime = 0;
  static uint32_t totalSamplesWritten = 0;
  static uint32_t totalUSBWrites = 0;
  static uint32_t totalUSBWriteFailures = 0;
  static uint32_t bufferUnderruns = 0;
  
  // Send USB packet every 1ms for low latency - use micros() for precise timing
  // Handle micros() overflow correctly (wraps every ~71 minutes)
  uint32_t currentTimeMicros = micros();
  uint32_t elapsedMicros = currentTimeMicros - lastSendTime;
  
  // Check if at least 1000 microseconds (1ms) have passed
  if (elapsedMicros >= 1000) {
    // Update timing immediately to maintain precise 1ms interval
    lastSendTime = currentTimeMicros;
    
    // Atomically calculate available samples (disable interrupts to prevent race conditions)
    uint16_t samplesAvailable;
    uint16_t readPos, writePos;
    noInterrupts();
    readPos = usbBufferReadPos;
    writePos = usbBufferWritePos;
    interrupts();
    
    if (writePos >= readPos) {
      samplesAvailable = writePos - readPos;
    } else {
      samplesAvailable = USB_BUFFER_SIZE - readPos + writePos;
    }
    
    // CRITICAL FIX: Send 48 samples per 1ms (matches capture rate at 48kHz)
    // Always send a packet every 1ms - send silence if buffer underrun
    if (samplesAvailable >= 48) {
      // Copy samples from ring buffer to USB packet (minimize interrupt disable time)
      noInterrupts();
      uint16_t currentReadPos = usbBufferReadPos;
      interrupts();
      
      // Copy without interrupts disabled (faster, safe since we already validated size)
      for (int i = 0; i < 48; i++) {
        usbPacket[i] = usbAudioBuffer[currentReadPos];
        currentReadPos = (currentReadPos + 1) % USB_BUFFER_SIZE;
      }
      
      // Update read position atomically
      noInterrupts();
      usbBufferReadPos = currentReadPos;
      interrupts();
    } else {
      // Buffer underrun - send silence to prevent audio gaps
      for (int i = 0; i < 48; i++) {
        usbPacket[i] = 0;
      }
      bufferUnderruns++;
    }
    
    // Send packet to USB (96 bytes = 48 samples * 2 bytes)
    // Only send when endpoint is ready to avoid failures
    #if !ENABLE_SERIAL_DEBUG
    uint32_t bytesAvailable = USBAudioInput.canWrite();
    if (bytesAvailable >= 96) {
      uint32_t bytesWritten = USBAudioInput.write(usbPacket, 96);
      if (bytesWritten > 0) {
        totalUSBWrites++;
        totalSamplesWritten += 48;
      } else {
        // Only count as failure if endpoint was ready but write returned 0
        totalUSBWriteFailures++;
      }
    }
    // If endpoint not ready (bytesAvailable == 0), don't count as failure
    // This is normal for isochronous endpoints - host may not poll every single millisecond
    #endif
    
    // Display logging TEMPORARILY DISABLED for performance testing
    // Re-enable by uncommenting below when needed for debugging
    /*
    #if ENABLE_DISPLAY_LOG
    uint32_t currentTime = millis();
    if (currentTime - lastDebugTime >= 2000) {
      lastDebugTime = currentTime;
      #if !ENABLE_SERIAL_DEBUG
        // Clear only status area (3 lines) - much faster than full screen clear
        tft.fillRect(0, 0, tft.width(), DISPLAY_LOG_LINE_HEIGHT * 3, BLACK);
        display_log_line = 0;
        
        extern uint8_t streaming_alternate_setting;
        uint8_t ep = USBAudioInput.getEndpoint();
        uint32_t ep_status = UOTGHS->UOTGHS_DEVEPTISR[ep];
        bool txini_set = (ep_status & UOTGHS_DEVEPTISR_TXINI) != 0;
        bool endpoint_enabled = (UOTGHS->UOTGHS_DEVEPT & (UOTGHS_DEVEPT_EPEN0 << ep)) != 0;
        
        LOG_PRINTLN("S:" + String(streaming_alternate_setting) + " TX:" + String(txini_set ? 1 : 0) + " EN:" + String(endpoint_enabled ? 1 : 0));
        LOG_PRINTLN("W:" + String(totalUSBWrites) + " F:" + String(totalUSBWriteFailures) + " U:" + String(bufferUnderruns));
        LOG_PRINTLN("Buf:" + String(samplesAvailable) + " EP:" + String(ep));
      #else
        LOG_PRINTLN("(Serial mode)");
      #endif
    }
    #endif
    */
  }
}

void codecRxReadyInterrupt(HiFiChannelID_t channel) {
  if (channel == HIFI_CHANNEL_ID_1) {
    // Left channel - ignore for now
    (void)HiFi.read(); // Read and discard
  } else {
    // Right channel - this is our audio data
    rdat = (HiFi.read() & 0xfffff000);  // ADAU7002 outputs 20-bit PCM
    if (ISR_RxMute) {
      rdat = 0;
    }

    rdat_cnt++;

    // USB streaming: Fill USB audio buffer with 16-bit signed PCM
    if (bufAccessGate) {
      // Convert 20-bit PCM to 16-bit signed PCM for USB
      int16_t sample = (int16_t)(rdat >> 16);
      
      // Skip first 100ms to avoid startup noise
      if (rdat_cnt >= (100 * samplingRate / 1000)) {
        // Check if buffer has space
        uint16_t nextWritePos = (usbBufferWritePos + 1) % USB_BUFFER_SIZE;
        if (nextWritePos != usbBufferReadPos) {
          usbAudioBuffer[usbBufferWritePos] = sample;
          usbBufferWritePos = nextWritePos;
        }
        // If buffer is full, drop this sample (overflow protection)
      }
    }
  }
}

void writeSonomaGain() {
  uint8_t byteMSB, byteLSB;
  uint8_t i;

  ReadSoloma(RegPDMCtlGain);
  i = recived[3] & 0x7;    // Retrieve b2..b0

  byteMSB = uint8_t(pdmGain >> 5);
  byteLSB = uint8_t(pdmGain << 3) | i;
  WriteSoloma(RegPDMCtlGain, byteMSB, byteLSB);
}

void writeSonomaOpMode() {
  // Always use ENC mode
    WriteSoloma(RegOpMode, 0x0, OpModeENC);
}

void BeginSoloma() {
  ISR_RxMute = 1; 
  HWResetSoloma();

  // Set PDM frequency for 48kHz
  WriteSoloma(RegPDMFreq, 0x0, PDM3M072Hz);
  ReadSoloma(RegPDMFreq);

  // Set operation mode to ENC
  writeSonomaOpMode();
  ReadSoloma(RegOpMode);

  // Set gain
  writeSonomaGain();
  ReadSoloma(RegPDMCtlGain);

  // Set PDM mode
  WriteSoloma(RegPDMMode, 0x0, 0x0);    // Reset default
  ReadSoloma(RegPDMMode);

  ISR_RxMute = 0;
}

void WriteSoloma(uint8_t Addr, uint8_t byteMSB, uint8_t byteLSB) {
  digitalWrite(H11, HIGH);

  #if ENABLE_DISPLAY_LOG || ENABLE_SERIAL_DEBUG
  String logMsg = "W: " + String(Addr) + "=" + String(byteMSB) + "," + String(byteLSB);
  LOG_PRINTLN(logMsg.c_str());
  #endif

  Wire.beginTransmission(NCVaddr);      
  Wire.write(CmdWriteSet);                     
  Wire.write(Addr);                     
  Wire.endTransmission(true);

  delay(1);

  Wire.beginTransmission(NCVaddr);      
  Wire.write(Addr);                     
  Wire.write(byteMSB);
  Wire.write(byteLSB);
  Wire.endTransmission(true);  

  delay(1);

  Wire.beginTransmission(NCVaddr);      
  Wire.write(CmdWriteClear);                     
  Wire.write(CmdWriteClear);                     
  Wire.endTransmission(true);  

  digitalWrite(H11, LOW);
}

void ReadSoloma(uint8_t Addr) {
  #if ENABLE_DISPLAY_LOG || ENABLE_SERIAL_DEBUG
  String logMsg = "R: ADDR=" + String(Addr);
  LOG_PRINTLN(logMsg.c_str());
  #endif
  
  digitalWrite(H13, HIGH);
  
  Wire.beginTransmission(NCVaddr);      
  Wire.write(CmdReadSet);                     
  Wire.write(Addr);                     
  Wire.endTransmission(true);                    
  
  digitalWrite(H13, LOW);
  delay(1);
  
  digitalWrite(H13, HIGH);
  Wire.requestFrom(NCVaddr, 4, true);  

  uint8_t byteRx = 0;
  while (Wire.available()) {
    recived[byteRx] = Wire.read();
    byteRx++;
  }
  
  #if ENABLE_DISPLAY_LOG || ENABLE_SERIAL_DEBUG
  String logMsg2 = "Rx: " + String(byteRx) + " bytes";
  LOG_PRINTLN(logMsg2.c_str());
  #endif
  
  digitalWrite(H13, LOW);
  delay(1);
  
  digitalWrite(H13, HIGH);
  Wire.beginTransmission(NCVaddr);      
  Wire.write(CmdReadClear);                     
  Wire.write(CmdReadClear);                     
  Wire.endTransmission(true);  

  digitalWrite(H13, LOW);
}

void HWResetSoloma() {
  pinMode(SolomaRstN, OUTPUT);
  digitalWrite(SolomaRstN, LOW);
  delay(100);
  digitalWrite(SolomaRstN, HIGH);
}

void Mute() {    
  digitalWrite(MUTE_CTRL, HIGH);
}

void UnMute() {
  digitalWrite(MUTE_CTRL, LOW);
}