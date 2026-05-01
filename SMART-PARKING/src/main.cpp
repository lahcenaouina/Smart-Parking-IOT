#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <PubSubClient.h>
#include <WiFi.h>




const char* ssid = "Wokwi-GUEST";
const char* password = "";

const char* mqtt_server = "broker.hivemq.com";
const char* topic = "esp32/SlotsCarParkingDisponible2388378738738738738";

WiFiClient espClient;
PubSubClient client(espClient);


// ─── LCD ─────────────────────────────────────
LiquidCrystal_I2C lcd(0x27, 20, 4);

// ─── SERVOS ──────────────────────────────────
Servo entryDoor;
Servo exitDoor;

// ─── PINS ────────────────────────────────────
const int BUZZER_PIN = 13;
#define SS_PIN   5
#define RST_PIN  17

#define RED   12
#define GREEN 4

const int ENTRY_SERVO_PIN = 25;
const int EXIT_SERVO_PIN  = 26;
MFRC522 rfid(SS_PIN, RST_PIN);
// ─── ULTRASONIC ──────────────────────────────
#define ENTRY_TRIG_PIN   32
#define ENTRY_ECHO_PIN   33

#define ENTRY_CLOSE_TRIG_PIN  15
#define ENTRY_CLOSE_ECHO_PIN  16

#define EXIT_TRIG_PIN   14
#define EXIT_ECHO_PIN   35

#define EXIT_CLOSE_TRIG_PIN  27
#define EXIT_CLOSE_ECHO_PIN  34


// ─── PARKING SLOTS STATE ─────────────────────
bool slotFree[5] = {true, true, true, true, true};
int freeSlots = 5;

// ─── CONFIG ──────────────────────────────────
#define DOOR_OPEN_ANGLE   90
#define DOOR_CLOSE_ANGLE  0
bool checkRFID();
bool checkRFID() {

  if (!rfid.PICC_IsNewCardPresent()) return false;
  if (!rfid.PICC_ReadCardSerial()) return false;

  Serial.print("UID:");

  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    uid += String(rfid.uid.uidByte[i], HEX);
  }

  Serial.println(uid);

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  return true; // any card = valid
}



// void callback(char* topic, byte* payload, unsigned int length) {

//   Serial.println("\n📡 MQTT MESSAGE RECEIVED");

//   String message = "";

//   for (int i = 0; i < length; i++) {
//     message += (char)payload[i];
//   }

//   Serial.print("Topic: ");
//   Serial.println(topic);

//   Serial.print("Data: ");
//   Serial.println(message);

//   Serial.println("========================\n");
// }

void callback(char* topic, byte* payload, unsigned int length) {

  String message = "";

  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  Serial.println("\n📡 MQTT MESSAGE RECEIVED");
  Serial.println(message);

  // ─── PARSE SLOT DATA ─────────────────────
  freeSlots = 0;

  for (int i = 0; i < 5; i++) {

    String key = "SLOT" + String(i + 1) + ":";

    int start = message.indexOf(key);
    if (start == -1) continue;

    if (message.substring(start, start + key.length() + 4).indexOf("FREE") != -1) {
      slotFree[i] = true;
      freeSlots++;
    } else {
      slotFree[i] = false;
    }
  }

  Serial.print("Free slots: ");
  Serial.println(freeSlots);

  // ─── UPDATE LED ──────────────────────────
  if (freeSlots > 0) {
    digitalWrite(GREEN, HIGH);
    digitalWrite(RED, LOW);
  } else {
    digitalWrite(GREEN, LOW);
    digitalWrite(RED, HIGH);
  }
}

void setup_wifi() {

  Serial.print("Connecting to WiFi");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected");
}

void reconnect() {

  while (!client.connected()) {

    Serial.print("Connecting to MQTT...");

    String clientId = "MASTER-ESP32-";
    clientId += String(random(0xffff), HEX);

    if (client.connect(clientId.c_str())) {

      Serial.println(" connected");

      client.subscribe(topic);

    } else {

      Serial.print(" failed, rc=");
      Serial.println(client.state());

      delay(2000);
    }
  }
}

// ─── DISTANCE FUNCTION ───────────────────────
long readDistance(int trig, int echo) {
  digitalWrite(trig, LOW);
  delayMicroseconds(2);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);

  long duration = pulseIn(echo, HIGH, 25000);
  if (duration == 0) return 999;

  return duration * 0.034 / 2;
}

// ─── SENSORS ────────────────────────────────
long entryDist()      { return readDistance(ENTRY_TRIG_PIN, ENTRY_ECHO_PIN); }
long entryClose()     { return readDistance(ENTRY_CLOSE_TRIG_PIN, ENTRY_CLOSE_ECHO_PIN); }
long exitDist()       { return readDistance(EXIT_TRIG_PIN, EXIT_ECHO_PIN); }
long exitClose()      { return readDistance(EXIT_CLOSE_TRIG_PIN, EXIT_CLOSE_ECHO_PIN); }
bool fakeRFIDScan() {
  delay(800);   // simulate scan time
  return true;   // always valid
}
// ─── BUZZER ────────────────────────────────
void beep() {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(100);
  digitalWrite(BUZZER_PIN, LOW);
}

// ─── SETUP ──────────────────────────────────
void setup() {
  Serial.begin(115200);
  pinMode(RED, OUTPUT);
  pinMode(GREEN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  pinMode(ENTRY_TRIG_PIN, OUTPUT);
  pinMode(ENTRY_ECHO_PIN, INPUT);
  pinMode(ENTRY_CLOSE_TRIG_PIN, OUTPUT);
  pinMode(ENTRY_CLOSE_ECHO_PIN, INPUT);

  pinMode(EXIT_TRIG_PIN, OUTPUT);
  pinMode(EXIT_ECHO_PIN, INPUT);
  pinMode(EXIT_CLOSE_TRIG_PIN, OUTPUT);
  pinMode(EXIT_CLOSE_ECHO_PIN, INPUT);

  entryDoor.attach(ENTRY_SERVO_PIN);
  exitDoor.attach(EXIT_SERVO_PIN);

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  setup_wifi();

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  // ─────────────────────────────
  // 🚀 STARTUP TEST SEQUENCE
  // ─────────────────────────────


  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SYSTEM TEST...");

  delay(1000);

  // 🔊 Buzzer test
  lcd.setCursor(0, 1);
  lcd.print("BUZZER TEST");
  beep();
  delay(500);

  // 🚪 Entry servo test
  lcd.clear();
  lcd.print("ENTRY SERVO TEST");

  entryDoor.write(90);
  beep();
  delay(800);

  entryDoor.write(0);
  delay(800);

  // 🚪 Exit servo test
  lcd.clear();
  lcd.print("EXIT SERVO TEST");

  exitDoor.write(90);
  beep();
  delay(800);

  exitDoor.write(0);
  delay(800);

  SPI.begin(18, 19, 23, 5);  // SCK, MISO, MOSI, SS
  rfid.PCD_Init();

  // ✅ Finish
  lcd.clear();
  lcd.print("SYSTEM READY");
  beep();
  delay(1000);
  lcd.clear();
}
// ─── LOOP (NO BLOCKING LOGIC) ───────────────
void loop() {
  if (!client.connected()) {
    reconnect();
  }

  client.loop();
  lcd.setCursor(0, 3);   // bottom row
  lcd.print(freeSlots);
  lcd.print("/5   ");
  long e = entryDist();
  long ec = entryClose();
  long x = exitDist();
  long xc = exitClose();

  // Serial.println("──── SENSOR READINGS ────");
  // Serial.print("Entry: "); Serial.println(e);
  // Serial.print("Entry Close: "); Serial.println(ec);
  // Serial.print("Exit: "); Serial.println(x);
  // Serial.print("Exit Close: "); Serial.println(xc);

  // ─── ENTRY OPEN ──────────────────────────
 // ─── ENTRY OPEN ──────────────────────────
if (e >= 0 && e <= 100) {

  lcd.clear();
  lcd.setCursor(0, 0);

  if (freeSlots > 0) {

    lcd.print("WELCOME BACK!");
    lcd.setCursor(0, 1);
    lcd.print("SCAN CARD");

    lcd.setCursor(0, 2);
    lcd.print("SLOTS AVAILABLE");

    digitalWrite(GREEN, HIGH);
    digitalWrite(RED, LOW);

    if (checkRFID()) {

      // assign slot 1 or 2 (simple rule)
      int assigned = -1;
      for (int i = 0; i < 5; i++) {
        if (slotFree[i]) {
          assigned = i + 1;
          break;
        }
      }

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("ACCESS GRANTED");
      lcd.setCursor(0, 1);
      lcd.print("GO TO SLOT ");
      lcd.print(assigned);

      entryDoor.write(DOOR_OPEN_ANGLE);
      beep();
      delay(1500);
    }

  } else {

    lcd.print("NO PARKING!");
    lcd.setCursor(0, 1);
    lcd.print("ENTRY BLOCKED");

    digitalWrite(GREEN, LOW);
    digitalWrite(RED, HIGH);

    beep();
    delay(1000);
  }
}
  // ─── ENTRY CLOSE ─────────────────────────
  if (ec <= 30) {

    entryDoor.write(DOOR_CLOSE_ANGLE);

    lcd.clear();
    lcd.print("ENTRY CLOSED");

    beep();
    delay(500);
  }

  // ─── EXIT OPEN ───────────────────────────
  if (x >= 0 && x <= 100) {

    lcd.clear();
    lcd.print("EXIT OPENING");

    exitDoor.write(DOOR_OPEN_ANGLE);
  }

  // ─── EXIT CLOSE ──────────────────────────
  if (xc <= 30) {

    exitDoor.write(DOOR_CLOSE_ANGLE);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("BYE!");
    lcd.setCursor(0, 1);
    lcd.print("SEE YOU SOON");

    beep();
    delay(500);
  }

  delay(200);
}