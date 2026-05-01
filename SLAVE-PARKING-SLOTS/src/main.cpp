#include <WiFi.h>
#include <PubSubClient.h>

const char* ssid = "Wokwi-GUEST";
const char* password = "";

const char* mqtt_server = "broker.hivemq.com";
const char* topic = "esp32/SlotsCarParkingDisponible2388378738738738738";
#define pin_light 5
const int trigPins[5] = {4, 16, 17, 18, 19};
const int echoPins[5] = {34, 35, 32, 33, 27};

WiFiClient espClient;
PubSubClient client(espClient);

// Distance threshold
const float THRESHOLD = 10.0; // cm

// Store previous slot states
bool previousState[5] = {false, false, false, false, false};
// false = FREE
// true  = NOT_FREE

// --------------------------------------------------
// WIFI
// --------------------------------------------------
void setup_wifi() {

  Serial.println();
  Serial.print("Connecting to WiFi");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected");
}

// --------------------------------------------------
// MQTT CALLBACK
// --------------------------------------------------
void callback(char* topic, byte* payload, unsigned int length) {

  Serial.print("Message received: ");

  for (int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
  }

  Serial.println();
}

// --------------------------------------------------
// MQTT RECONNECT
// --------------------------------------------------
void reconnect() {

  while (!client.connected()) {

    Serial.print("Connecting to MQTT...");

    String clientId = "ESP32Sender-";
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

// --------------------------------------------------
// READ DISTANCE
// --------------------------------------------------
float readDistanceCM(int trigPin, int echoPin) {

  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);

  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);

  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH, 30000);

  if (duration == 0) {
    return -1;
  }

  return duration * 0.034 / 2;
}

// --------------------------------------------------
// SETUP
// --------------------------------------------------
void setup() {

  Serial.begin(9600);
  pinMode(pin_light, OUTPUT);
  for (int i = 0; i < 5; i++) {
    pinMode(trigPins[i], OUTPUT);
    pinMode(echoPins[i], INPUT);
  }

  setup_wifi();

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  Serial.println("\nSYSTEM READY");
}

// --------------------------------------------------
// LOOP
// --------------------------------------------------
void loop() {

  if (!client.connected()) {
    reconnect();
  }

  client.loop();

  bool changed = false;

  String payload = "";

  for (int i = 0; i < 5; i++) {

    float distance = readDistanceCM(trigPins[i], echoPins[i]);

    bool currentState;

    // true = occupied
    if (distance > 0 && distance <= THRESHOLD) {
      currentState = true;
    } else {
      currentState = false;
    }

    // Detect state change
    if (currentState != previousState[i]) {

      changed = true;

      previousState[i] = currentState;

      Serial.println("\n===== SLOT CHANGED =====");

      Serial.print("SLOT");
      Serial.print(i + 1);
      Serial.print(" -> ");

      if (currentState) {
        Serial.println("NOT_FREE");
      } else {
        Serial.println("FREE");
      }
    }

    // Build payload
    payload += "SLOT";
    payload += String(i + 1);
    payload += ":";

    if (currentState) {
      payload += "NOT_FREE";
    } else {
      payload += "FREE";
    }

    if (i < 4) {
      payload += ",";
    }
  }

  // Send ONLY if something changed
  if (changed) {
    digitalWrite(pin_light, HIGH);
    delay(100);
    digitalWrite(pin_light, LOW);
    client.publish(topic, payload.c_str());

    Serial.println("--------------------------");
    Serial.println("Published:");
    Serial.println(payload);
    Serial.println("==========================");
  }

  delay(500);
}