// EMG_Modelo: ESP32 of the EMG circuit that RUNS THE TRAINED MODEL (emg_model.h) on the board.
//
// It is EMG_Emisor (BallenaMonitor) plus the model:
//   ADC 1 kHz (x4 averaged, calibrated mV) -> notch 60 Hz -> high-pass 20 Hz
//   -> low-pass 300 Hz -> artifact rejection (|y| > 1 V = 0)            = emg_mV of the dataset
//   -> every 250 ms: emg_features() (RMS, WL) -> emg_model_predict() -> 1 = mover, 0 = reposo
// The filter chain is the same as EMG_Captura_BLE, so the model sees the same signal it was trained on.
//
// What it sends (ESP-NOW, the same EmgMsg as EMG_Emisor, so the whale and the turtle keep working):
//   every 20 ms: {RMS envelope, peak, DC level, flags}
//   flags bit0 = saturated, bit1 = filters warming up, bit2 = MODEL SAYS MOVER (new; the whale ignores it for now)
// What it shows on the board:
//   built-in LED (GPIO2) ON while the model says "mover".
//   Serial Monitor 115200: 'm' = model line every 250 ms on/off, 'p' = plot on/off, '?' = status.
//
// Board in Arduino: "ESP32 Dev Module". Keep in this folder:
//   emg_model.h      copy of firmware/emg_model/emg_model.h (code/train_model.py --test writes that one;
//                    copy it here again after a new training)
//   motor_protocol.h identical to the one of BallenaMonitor (ESP-NOW channel 6)
// Upload: arduino-cli compile -b esp32:esp32:esp32 -u -p COMx firmware/EMG_Modelo

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <math.h>

#include "emg_model.h"
#include "motor_protocol.h"

// ---- Configuration ------------------------------------------------------------
constexpr int EMG_PIN = 35;   // ADC1 (works with Wi-Fi / ESP-NOW on)
constexpr int LED_PIN = 2;    // built-in LED of the ESP32 DevKit (-1 = none)

// Broadcast: works without knowing the MAC of the screen.
uint8_t screenAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

constexpr uint32_t FS_HZ = 1000;
constexpr int OVERSAMPLE = 4;
constexpr uint32_t RMS_WINDOW_MS = 150;   // envelope for the whale (same as EMG_Emisor)
constexpr float ALPHA_RMS = 0.02f;
constexpr float ARTIFACT_MV = 1000.0f;
constexpr uint32_t WARMUP_MS = 1000;
constexpr float DC_TAU_S = 0.5f;
constexpr float SAT_LOW_MV = 20.0f;
constexpr float SAT_HIGH_MV = 3050.0f;

constexpr uint8_t FLAG_SATURATED = 1;
constexpr uint8_t FLAG_WARMING = 2;
constexpr uint8_t FLAG_MODEL_MOVER = 4;

constexpr uint32_t RMS_N = FS_HZ * RMS_WINDOW_MS / 1000;
constexpr uint32_t WARMUP_SAMPLES = FS_HZ * WARMUP_MS / 1000;
constexpr uint32_t SAT_HOLD_SAMPLES = FS_HZ / 2;

// ---- Biquads (fs = 1000 Hz), the same as EMG_Emisor and EMG_Captura_BLE -----------
struct Biquad {
  float b0, b1, b2, a1, a2;
  float x1, x2, y1, y2;
  float process(float x) {
    float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x; y2 = y1; y1 = y;
    return y;
  }
};
static Biquad notch60 = {0.97618f, -1.81526f, 0.97618f, -1.80379f, 0.94090f, 0, 0, 0, 0};
static Biquad hp20    = {0.91497f, -1.82994f, 0.91497f, -1.82272f, 0.83718f, 0, 0, 0, 0};
static Biquad lp300   = {0.39134f,  0.78268f, 0.39134f,  0.36953f, 0.19582f, 0, 0, 0, 0};

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

// Envelope for the whale
static float sq[RMS_N];
static double sqSum = 0;
static uint32_t sqIdx = 0;
static float rmsSuave = 0;
static float dcMean = -1;
static uint32_t satHold = 0;
static uint32_t nSamples = 0;
static float peakSend = 0;

// Model windows: the timer fills one buffer while loop() reads the other one
static float win[2][EMG_MODEL_WINDOW];
static uint8_t winFill = 0;           // buffer the timer is filling
static uint32_t winPos = 0;
static volatile int8_t winReady = -1; // buffer ready for loop(), -1 = none
static volatile uint32_t winLost = 0; // windows loop() did not read in time

static void sampleCb(void *) {
  uint32_t acc = 0;
  for (int i = 0; i < OVERSAMPLE; i++) acc += analogReadMilliVolts(EMG_PIN);
  float v = (float)acc / OVERSAMPLE;

  if (dcMean < 0) dcMean = v;
  dcMean += (v - dcMean) * (1.0f / (FS_HZ * DC_TAU_S));

  float y = lp300.process(hp20.process(notch60.process(v)));
  float ym = (fabsf(y) > ARTIFACT_MV) ? 0 : y;   // = emg_mV of the dataset

  // envelope (whale)
  float s = ym * ym;
  sqSum += s - sq[sqIdx];
  sq[sqIdx] = s;
  if (++sqIdx >= RMS_N) {
    sqIdx = 0;
    double t = 0;
    for (uint32_t i = 0; i < RMS_N; i++) t += sq[i];
    sqSum = t;
  }
  float rms = sqrtf((float)(sqSum > 0 ? sqSum / RMS_N : 0));
  rmsSuave += ALPHA_RMS * (rms - rmsSuave);

  if (v <= SAT_LOW_MV || v >= SAT_HIGH_MV) satHold = SAT_HOLD_SAMPLES;
  else if (satHold > 0) satHold--;

  // model window (250 samples = 250 ms)
  win[winFill][winPos++] = ym;
  if (winPos >= EMG_MODEL_WINDOW) {
    winPos = 0;
    if (winReady >= 0) winLost = winLost + 1;
    winReady = winFill;
    winFill ^= 1;
  }

  portENTER_CRITICAL(&mux);
  nSamples++;
  if (fabsf(ym) > peakSend) peakSend = fabsf(ym);
  portEXIT_CRITICAL(&mux);
}

static esp_timer_handle_t timer = nullptr;
static bool espNowOk = false;
static uint8_t seq = 0;
static uint32_t sentOk = 0, sentFail = 0;
static bool plotOn = false, modelPrintOn = true;

// Last answer of the model
static int modelMover = 0;
static float modelRms = 0, modelWl = 0;
static uint32_t nWindows = 0, nMover = 0;

static uint16_t clampU16(float x) {
  if (x < 0) return 0;
  if (x > 65535) return 65535;
  return (uint16_t)lroundf(x);
}

static void runModel() {
  int8_t r = winReady;
  if (r < 0) return;
  winReady = -1;

  float f[2];
  emg_features(win[r], EMG_MODEL_WINDOW, f);   // f[0] = RMS (mV), f[1] = WL
  portENTER_CRITICAL(&mux);
  uint32_t n = nSamples;
  portEXIT_CRITICAL(&mux);
  // no answer while the filters warm up or the input is saturated (fail safe = reposo)
  int p = (n < WARMUP_SAMPLES || satHold > 0) ? 0 : emg_model_predict(f);

  modelRms = f[0];
  modelWl = f[1];
  modelMover = p;
  nWindows++;
  if (p) nMover++;
  if (LED_PIN >= 0) digitalWrite(LED_PIN, p ? HIGH : LOW);

  if (modelPrintOn && !plotOn) {
    Serial.printf("[MODEL] rms=%.1f mV wl=%.0f -> %s\n", (double)f[0], (double)f[1], p ? "MOVER" : "reposo");
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  analogReadResolution(12);
  analogSetPinAttenuation(EMG_PIN, ADC_11db);
  analogReadMilliVolts(EMG_PIN);
  if (LED_PIN >= 0) {
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);
  }

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() == ESP_OK) {
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, screenAddress, 6);
    peer.channel = ESPNOW_CHANNEL;
    peer.encrypt = false;
    espNowOk = esp_now_add_peer(&peer) == ESP_OK;
  }
  Serial.printf("[EMG_Modelo] MAC %s, channel %u, ESP-NOW %s. Pin %d.\n", WiFi.macAddress().c_str(),
                ESPNOW_CHANNEL, espNowOk ? "OK" : "ERROR", EMG_PIN);
  Serial.printf("[EMG_Modelo] model: RMS threshold %.1f mV on windows of %d ms. 'm' = model line, 'p' = plot, '?' = status\n",
                (double)EMG_MODEL_RMS_THRESHOLD, EMG_MODEL_WINDOW);

  esp_timer_create_args_t args = {};
  args.callback = sampleCb;
  args.name = "emg";
  esp_timer_create(&args, &timer);
  esp_timer_start_periodic(timer, 1000000ULL / FS_HZ);
}

void loop() {
  runModel();

  static uint32_t lastSend = 0;
  uint32_t now = millis();
  if (now - lastSend >= EMG_MSG_PERIOD_MS) {
    lastSend = now;
    EmgMsg m;
    portENTER_CRITICAL(&mux);
    float pk = peakSend;
    peakSend = 0;
    uint32_t n = nSamples;
    portEXIT_CRITICAL(&mux);
    m.magic = EMG_MSG_MAGIC;
    m.seq = seq++;
    m.rms_x10 = clampU16(rmsSuave * 10.0f);
    m.peak_x10 = clampU16(pk * 10.0f);
    m.input_mv = clampU16(dcMean);
    m.flags = (satHold > 0 ? FLAG_SATURATED : 0) | (n < WARMUP_SAMPLES ? FLAG_WARMING : 0) |
              (modelMover ? FLAG_MODEL_MOVER : 0);
    if (espNowOk) {
      if (esp_now_send(screenAddress, (uint8_t *)&m, sizeof(m)) == ESP_OK) sentOk++;
      else sentFail++;
    }
  }

  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'm' || c == 'M') {
      modelPrintOn = !modelPrintOn;
      Serial.printf("[MODEL] lines %s\n", modelPrintOn ? "ON" : "OFF");
    } else if (c == 'p' || c == 'P') {
      plotOn = !plotOn;
      Serial.printf("[EMG] plot %s\n", plotOn ? "ON" : "OFF");
    } else if (c == '?') {
      Serial.printf("[EMG] input=%.0f mV envelope=%.1f mV saturated=%d sent=%lu failed=%lu\n", (double)dcMean,
                    (double)rmsSuave, satHold > 0, (unsigned long)sentOk, (unsigned long)sentFail);
      Serial.printf("[MODEL] windows=%lu mover=%lu lost=%lu last: rms=%.1f wl=%.0f -> %s\n",
                    (unsigned long)nWindows, (unsigned long)nMover, (unsigned long)winLost, (double)modelRms,
                    (double)modelWl, modelMover ? "MOVER" : "reposo");
    }
  }

  // Serial Plotter: model RMS, threshold and answer
  static uint32_t lastPlot = 0;
  if (plotOn && now - lastPlot >= 50) {
    lastPlot = now;
    Serial.printf("RMS_250ms:%.1f,Threshold:%.1f,Model:%d,Envelope:%.1f\n", (double)modelRms,
                  (double)EMG_MODEL_RMS_THRESHOLD, modelMover ? 200 : 0, (double)rmsSuave);
  }
}
