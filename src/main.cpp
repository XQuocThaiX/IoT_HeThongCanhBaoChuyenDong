
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

// ================= WIFI =================
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ================= MQTT =================
const char* mqttServer = "80de3e003aaf497985c6c01f86371b64.s1.eu.hivemq.cloud";
const int mqttPort = 8883;
const char* mqttUser = "Nhom1s6";
const char* mqttPassword = "Nhom123456";

const char* statusTopic  = "nhom1";          // gửi trạng thái
const char* controlTopic = "nhom1_control";  // nhận ON / OFF

WiFiClientSecure espClient;
PubSubClient client(espClient);

// ================= HARDWARE =================
#define PIR_PIN     14
#define LED_PIN     12
#define BUZZER_PIN  27
#define SWITCH_PIN  26   // công tắc vật lý

bool alarmActive = false;
bool systemEnabled = true;   // trạng thái hệ thống (Dashboard)

// ================= MELODY =================
#define NOTE_C4  262
#define NOTE_D4  294
#define NOTE_E4  330
#define NOTE_F4  349
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_B4  494
#define NOTE_C5  523
#define NOTE_AS4 466

int melody[] = {
  NOTE_C4, NOTE_C4, NOTE_D4, NOTE_C4, NOTE_F4, NOTE_E4,
  NOTE_C4, NOTE_C4, NOTE_D4, NOTE_C4, NOTE_G4, NOTE_F4,
  NOTE_C4, NOTE_C4, NOTE_C5, NOTE_A4, NOTE_F4, NOTE_E4, NOTE_D4,
  NOTE_AS4, NOTE_AS4, NOTE_A4, NOTE_F4, NOTE_G4, NOTE_F4
};

int durations[] = {
  4, 4, 2, 2, 2, 1,
  4, 4, 2, 2, 2, 1,
  4, 4, 2, 2, 2, 2, 1,
  4, 4, 2, 2, 2, 1
};

// ================= PLAY MELODY =================
void playMelody() {
  for (int i = 0; i < 26; i++) {
    if (!systemEnabled) break;
    if (digitalRead(PIR_PIN) == LOW) break;

    int duration = 1000 / durations[i];
    tone(BUZZER_PIN, melody[i], duration);
    delay(duration * 1.3);
  }
}

// ================= WIFI =================
void setup_wifi() {
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connected");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

// ================= MQTT CALLBACK =================
void callback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }

  if (String(topic) == controlTopic) {
    if (msg == "ON") {
      systemEnabled = true;
      Serial.println("SYSTEM ON");
    } 
    else if (msg == "OFF") {
      systemEnabled = false;
      alarmActive = false;
      digitalWrite(LED_PIN, LOW);
      noTone(BUZZER_PIN);
      Serial.println("SYSTEM OFF");
    }
  }
}

// ================= MQTT RECONNECT =================
void reconnect() {
  static bool firstAttempt = true;

  while (!client.connected()) {
    if (firstAttempt) {
      Serial.print("Connecting to MQTT...");
      firstAttempt = false;
    }

    espClient.setInsecure();

    if (client.connect("ESP32Client", mqttUser, mqttPassword)) {
      Serial.println("connected");
      client.subscribe(controlTopic);   // nhận lệnh ON/OFF
    } else {
      delay(5000);
    }
  }

  firstAttempt = true;
}


// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  pinMode(PIR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(SWITCH_PIN, INPUT_PULLUP);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  setup_wifi();

  client.setServer(mqttServer, mqttPort);
  client.setCallback(callback);
}

// ================= LOOP =================
void loop() {
  if (!client.connected()) reconnect();
  client.loop();

  // nếu Dashboard OFF → bỏ qua toàn bộ
  if (!systemEnabled) {
    alarmActive = false;
    digitalWrite(LED_PIN, LOW);
    noTone(BUZZER_PIN);
    client.publish(statusTopic, "system_off");
    delay(50);
    return;
  }

  // công tắc vật lý OFF
  if (digitalRead(SWITCH_PIN) == LOW) {
    alarmActive = false;
    digitalWrite(LED_PIN, LOW);
    noTone(BUZZER_PIN);
    delay(50);
    return;
  }

  int motion = digitalRead(PIR_PIN);

  // phát hiện chuyển động
  if (motion == HIGH && !alarmActive) {
    alarmActive = true;
    digitalWrite(LED_PIN, HIGH);
    Serial.println("Phát hiện chuyển động!");
    client.publish(statusTopic, "motion detected");
    playMelody();
  }

  // hết chuyển động
  if (motion == LOW && alarmActive) {
    alarmActive = false;
    digitalWrite(LED_PIN, LOW);
    noTone(BUZZER_PIN);
    Serial.println("Đã tắt (PIR không còn phát hiện).");
    client.publish(statusTopic, "motion ended");
  }

  delay(50);
}
