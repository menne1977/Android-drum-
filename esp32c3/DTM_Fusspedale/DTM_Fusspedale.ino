/*
  DTM Fusspedale – ESP32-C3 als Bluetooth-Tastatur für DTM Titan Drums
  ---------------------------------------------------------------------
  2 Bassdrum-Pedale + 1 Hi-Hat-Pedal mit linearen Hall-Sensoren (z. B. SS49E / 49E)
  und je einem kleinen Magneten am Pedal bzw. am Beater.

  Verdrahtung (ESP32-C3 SuperMini o. ä.):
    Hall-Sensor VCC -> 3V3      GND -> GND
    Bass L  OUT -> GPIO0
    Bass R  OUT -> GPIO1
    Hi-Hat  OUT -> GPIO3
    (GPIO8 = eingebaute LED, leuchtet wenn verbunden)

  Gesendete Tasten (passen zur App/HTML „DTM Titan Drums“):
    Bass L : A leise · S mittel · D laut
    Bass R : J leise · K mittel · L laut
    Hi-Hat : H gehalten = zu · G gehalten = halb offen · nichts = offen

  Arduino IDE: Board „ESP32C3 Dev Module“ (esp32-Core 2.x oder 3.x), „USB CDC On Boot: Enabled“.
  Keine Zusatz-Bibliothek nötig – nutzt die BLE-Bibliothek des esp32-Cores.

  Start: Pedale beim Einschalten NICHT treten (Ruhelage wird gemessen).
  Danach am Tablet unter Bluetooth „DTM Pedale“ koppeln.
  Seriellen Monitor (115200) öffnen und SERIAL_DEBUG auf 1 setzen, um Werte zu sehen.
*/
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <HIDTypes.h>

#define SERIAL_DEBUG 0

const int PIN_KICK_L = 0, PIN_KICK_R = 1, PIN_HH = 3, PIN_LED = 8;

// ---- Einstellungen (in Prozent des Pedalwegs) ----
const float KICK_START = 0.25;  // Beater beginnt Schlag
const float KICK_HIT   = 0.80;  // Beater trifft (Schlag wird gesendet)
const float KICK_REARM = 0.18;  // zurück -> wieder bereit
const uint32_t FAST_MS = 7, MID_MS = 16; // Zeit START->HIT: schneller = lauter
const float HH_HALF = 0.40, HH_CLOSED = 0.80, HH_HYST = 0.06;

// HID-Tastencodes
const uint8_t K_A = 0x04, K_S = 0x16, K_D = 0x07, K_J = 0x0D, K_K = 0x0E, K_L = 0x0F, K_H = 0x0B, K_G = 0x0A;

static const uint8_t REPORT_MAP[] = {
  0x05,0x01, 0x09,0x06, 0xA1,0x01, 0x85,0x01,
  0x05,0x07, 0x19,0xE0, 0x29,0xE7, 0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x08, 0x81,0x02,
  0x95,0x01, 0x75,0x08, 0x81,0x01,
  0x95,0x05, 0x75,0x01, 0x05,0x08, 0x19,0x01, 0x29,0x05, 0x91,0x02,
  0x95,0x01, 0x75,0x03, 0x91,0x01,
  0x95,0x06, 0x75,0x08, 0x15,0x00, 0x25,0x65, 0x05,0x07, 0x19,0x00, 0x29,0x65, 0x81,0x00,
  0xC0
};

BLEHIDDevice *hid;
BLECharacteristic *input;
volatile bool connected = false;

class SrvCB : public BLEServerCallbacks {
  void onConnect(BLEServer *s) override { connected = true; }
  void onDisconnect(BLEServer *s) override { connected = false; delay(50); BLEDevice::startAdvertising(); }
};

uint8_t heldKey = 0;  // dauerhaft gehaltene Taste (Hi-Hat H oder G)

void sendKeys(uint8_t tap) {
  if (!connected) return;
  uint8_t r[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  int i = 2;
  if (heldKey) r[i++] = heldKey;
  if (tap) r[i++] = tap;
  input->setValue(r, 8);
  input->notify();
}
void tapKey(uint8_t k) { sendKeys(k); delay(8); sendKeys(0); }

struct Pedal {
  int pin; float rest = 0, maxDev = 350; // maxDev wächst automatisch mit
  float pos = 0;
  void calibrate() { long s = 0; for (int i = 0; i < 64; i++) { s += analogRead(pin); delay(2); } rest = s / 64.0; }
  float read() {
    float dev = fabsf(analogRead(pin) - rest);
    if (dev > maxDev) maxDev = dev;
    pos = constrain(dev / maxDev, 0.0f, 1.0f);
    return pos;
  }
};

struct Kick {
  Pedal p; uint8_t soft, mid, hard;
  bool armed = true, moving = false; uint32_t tStart = 0;
  void update() {
    float x = p.read();
    if (armed) {
      if (!moving && x > KICK_START) { moving = true; tStart = millis(); }
      if (moving && x > KICK_HIT) {
        uint32_t dt = millis() - tStart;
        tapKey(dt <= FAST_MS ? hard : dt <= MID_MS ? mid : soft);
        armed = false; moving = false;
#if SERIAL_DEBUG
        Serial.printf("Kick Pin %d  dt=%lu ms\n", p.pin, dt);
#endif
      }
      if (moving && x < KICK_REARM) moving = false;
    } else if (x < KICK_REARM) armed = true;
  }
};

Kick kickL, kickR;
Pedal hh;
int hhLevel = 0; // 0 offen, 1 halb, 2 zu

void updateHH() {
  float x = hh.read();
  int lvl = hhLevel;
  if (x > HH_CLOSED) lvl = 2;
  else if (x < HH_CLOSED - HH_HYST && x > HH_HALF) lvl = 1;
  else if (x < HH_HALF - HH_HYST) lvl = 0;
  if (lvl != hhLevel) {
    hhLevel = lvl;
    heldKey = lvl == 2 ? K_H : lvl == 1 ? K_G : 0;
    sendKeys(0);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT); digitalWrite(PIN_LED, HIGH); // HIGH = aus (SuperMini)
  analogReadResolution(12);
  kickL.p.pin = PIN_KICK_L; kickL.soft = K_A; kickL.mid = K_S; kickL.hard = K_D;
  kickR.p.pin = PIN_KICK_R; kickR.soft = K_J; kickR.mid = K_K; kickR.hard = K_L;
  hh.pin = PIN_HH;
  delay(300);
  kickL.p.calibrate(); kickR.p.calibrate(); hh.calibrate();

  BLEDevice::init("DTM Pedale");
  BLEServer *srv = BLEDevice::createServer();
  srv->setCallbacks(new SrvCB());
  hid = new BLEHIDDevice(srv);
  input = hid->inputReport(1);
  hid->manufacturer()->setValue("DTM");
  hid->pnp(0x02, 0xe502, 0xa111, 0x0210);
  hid->hidInfo(0x00, 0x01);
  BLESecurity *sec = new BLESecurity();
  sec->setAuthenticationMode(ESP_LE_AUTH_BOND);
  hid->reportMap((uint8_t *)REPORT_MAP, sizeof(REPORT_MAP));
  hid->startServices();
  hid->setBatteryLevel(100);
  BLEAdvertising *adv = srv->getAdvertising();
  adv->setAppearance(HID_KEYBOARD);
  adv->addServiceUUID(hid->hidService()->getUUID());
  adv->setScanResponse(false);
  adv->start();
}

void loop() {
  digitalWrite(PIN_LED, connected ? LOW : HIGH);
  kickL.update();
  kickR.update();
  updateHH();
#if SERIAL_DEBUG
  static uint32_t t = 0;
  if (millis() - t > 200) { t = millis(); Serial.printf("L %.2f  R %.2f  HH %.2f (%d)\n", kickL.p.pos, kickR.p.pos, hh.pos, hhLevel); }
#endif
  delayMicroseconds(400); // ca. 2 kHz Abtastung
}
