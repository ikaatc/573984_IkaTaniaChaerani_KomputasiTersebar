
#include <DHT.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

// ==========================================
// KONFIGURASI PIN
// ==========================================

#define DHTPIN 4
#define DHTTYPE DHT11
#define RELAY1 26
#define RELAY2 27
#define RAIN_PIN 33
#define SERVO_PIN 18

// ==========================================
// KONFIGURASI WIFI DAN SERVER
// ==========================================

const char* ssid = "Salto Dulu";
const char* password = "qwertyuiop";
const char* serverUrl =
    "http://192.168.0.103:3000/api/sensor";

// ==========================================
// KONFIGURASI PERANGKAT
// ==========================================

DHT dht(DHTPIN, DHTTYPE);
Servo servoAtap;

const float batasSuhu = 20.0;
const int atapTerbuka = 0;
const int atapTertutup = 90;

// ==========================================
// IDENTITAS PENGIRIM QUEUE
// ==========================================

enum SensorType {
  SENSOR_DHT,
  SENSOR_HUJAN
};

// Struktur pesan yang dikirim melalui queue
struct SensorMessage {
  SensorType tipe;
  float suhu;
  float kelembapan;
  bool hujan;
  bool sensorValid;
};

// Struktur data hasil pemrosesan
struct SystemData {
  uint32_t id;
  float suhu;
  float kelembapan;
  bool hujan;
  bool sensorValid;
  bool kipasON;
  int sudutServo;
};

// ==========================================
// SATU MESSAGE QUEUE
// ==========================================

QueueHandle_t sensorQueue;

// ==========================================
// SHARED DATA
// ==========================================

SystemData sharedData = {};
bool dataReady = false;

// Melindungi shared data dari race condition
portMUX_TYPE dataMux = portMUX_INITIALIZER_UNLOCKED;

// ==========================================
// TASK A: SENSOR DHT11 (SENDER 1)
// ==========================================

void taskSensorDHT(void *parameter) {

  SensorMessage pesan = {};
  pesan.tipe = SENSOR_DHT;

  while (true) {

    // Membaca suhu dan kelembapan
    pesan.suhu = dht.readTemperature();
    pesan.kelembapan = dht.readHumidity();

    // Memeriksa validitas data sensor
    pesan.sensorValid =
        !isnan(pesan.suhu) &&
        !isnan(pesan.kelembapan);

    // Mengirim data ke queue
    xQueueSend(
      sensorQueue,
      &pesan,
      portMAX_DELAY
    );

    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// ==========================================
// TASK B: SENSOR HUJAN (SENDER 2)
// ==========================================

void taskSensorHujan(void *parameter) {

  SensorMessage pesan = {};
  pesan.tipe = SENSOR_HUJAN;

  while (true) {

    // Sensor aktif LOW
    pesan.hujan = digitalRead(RAIN_PIN) == LOW;

    // Mengirim data ke queue yang sama
    xQueueSend(
      sensorQueue,
      &pesan,
      portMAX_DELAY
    );

    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// ==========================================
// TASK C: ANALISIS DAN AKTUATOR (RECEIVER)
// ==========================================

void taskKontrol(void *parameter) {

  SensorMessage pesan;
  SystemData data = {};

  uint32_t id = 0;

  bool dhtDiterima = false;
  bool hujanDiterima = false;

  // Kondisi awal sistem
  data.kipasON = false;
  data.sensorValid = false;
  data.hujan = digitalRead(RAIN_PIN) == LOW;

  data.sudutServo =
      data.hujan ? atapTertutup : atapTerbuka;

  while (true) {

    // Menerima pesan dari satu queue
    if (xQueueReceive(
          sensorQueue,
          &pesan,
          portMAX_DELAY
        ) == pdTRUE) {

      // ----------------------------------
      // DATA DARI SENSOR DHT11
      // ----------------------------------

      if (pesan.tipe == SENSOR_DHT) {

        data.suhu = pesan.suhu;
        data.kelembapan = pesan.kelembapan;
        data.sensorValid = pesan.sensorValid;

        dhtDiterima = true;

        // Analisis kondisi suhu
        data.kipasON =
            data.sensorValid &&
            data.suhu >= batasSuhu;

        // Relay aktif LOW
        digitalWrite(
          RELAY2,
          data.kipasON ? LOW : HIGH
        );
      }

      // ----------------------------------
      // DATA DARI SENSOR HUJAN
      // ----------------------------------

      else if (pesan.tipe == SENSOR_HUJAN) {

        data.hujan = pesan.hujan;

        hujanDiterima = true;

        // Analisis kondisi hujan
        data.sudutServo =
            data.hujan
            ? atapTertutup
            : atapTerbuka;

        // Mengendalikan motor servo
        servoAtap.write(data.sudutServo);
      }

      // ----------------------------------
      // MEMPERBARUI SHARED DATA
      // ----------------------------------

      // Data dikirim ke dashboard setelah
      // kedua sensor memberikan pembacaan awal

      if (dhtDiterima && hujanDiterima) {

        data.id = ++id;

        portENTER_CRITICAL(&dataMux);

        sharedData = data;
        dataReady = true;

        portEXIT_CRITICAL(&dataMux);
      }
    }
  }
}

// ==========================================
// TASK D: KOMUNIKASI HTTP
// ==========================================

void taskKomunikasi(void *parameter) {

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);

  unsigned long terakhirCoba = millis();

  uint32_t idTerakhirDikirim = 0;
  bool pernahMengirim = false;

  SystemData data;

  while (true) {

    // ----------------------------------
    // MEMERIKSA KONEKSI WIFI
    // ----------------------------------

    if (WiFi.status() != WL_CONNECTED) {

      Serial.println(
        "WiFi belum terhubung. "
        "Kontrol lokal tetap berjalan."
      );

      if (millis() - terakhirCoba >= 10000UL) {

        terakhirCoba = millis();
        WiFi.reconnect();
      }

      vTaskDelay(pdMS_TO_TICKS(2000));
      continue;
    }

    // ----------------------------------
    // MENGAMBIL SHARED DATA
    // ----------------------------------

    bool tersedia;

    portENTER_CRITICAL(&dataMux);

    tersedia = dataReady;

    if (tersedia) {
      data = sharedData;
    }

    portEXIT_CRITICAL(&dataMux);

    // Memeriksa apakah tersedia data baru
    if (!tersedia ||
        (pernahMengirim &&
         data.id == idTerakhirDikirim)) {

      vTaskDelay(pdMS_TO_TICKS(2000));
      continue;
    }

    // ----------------------------------
    // MEMBENTUK DATA JSON
    // ----------------------------------

    String json = "{\"id\":" + String(data.id);

    json += ",\"sensorValid\":";
    json += data.sensorValid ? "true" : "false";

    json += ",\"suhu\":";
    json += data.sensorValid
            ? String(data.suhu, 2)
            : String("null");

    json += ",\"kelembapan\":";
    json += data.sensorValid
            ? String(data.kelembapan, 2)
            : String("null");

    json += ",\"hujan\":";
    json += data.hujan ? "true" : "false";

    json += ",\"kipas\":";
    json += data.kipasON ? "true" : "false";

    json += ",\"servo\":";
    json += String(data.sudutServo);

    json += "}";

    Serial.println(json);

    // ----------------------------------
    // MENGIRIM DATA KE SERVER
    // ----------------------------------

    WiFiClient client;
    HTTPClient http;

    if (http.begin(client, serverUrl)) {

      http.setConnectTimeout(2000);
      http.setTimeout(2000);

      http.addHeader(
        "Content-Type",
        "application/json"
      );

      int kode = http.POST(json);

      Serial.print("HTTP POST: ");
      Serial.println(kode);

      // Menandai data berhasil dikirim
      if (kode >= 200 && kode < 300) {

        idTerakhirDikirim = data.id;
        pernahMengirim = true;
      }

      else if (kode < 0) {

        Serial.println(
          HTTPClient::errorToString(kode)
        );
      }

      http.end();

    } else {

      Serial.println("HTTP begin gagal");
    }

    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  dht.begin();

  // Konfigurasi relay
  pinMode(RELAY1, OUTPUT);
  pinMode(RELAY2, OUTPUT);

  digitalWrite(RELAY1, HIGH);
  digitalWrite(RELAY2, HIGH);

  // Konfigurasi sensor hujan
  pinMode(RAIN_PIN, INPUT);

  // Konfigurasi servo
  servoAtap.setPeriodHertz(50);
  servoAtap.attach(SERVO_PIN);

  servoAtap.write(
    digitalRead(RAIN_PIN) == LOW
    ? atapTertutup
    : atapTerbuka
  );

  // ----------------------------------
  // MEMBUAT SATU QUEUE
  // ----------------------------------

  sensorQueue = xQueueCreate(
    5,
    sizeof(SensorMessage)
  );

  if (sensorQueue == NULL) {

    Serial.println("Gagal membuat Queue!");

    while (true) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }

  // ----------------------------------
  // MEMBUAT EMPAT TASK
  // ----------------------------------

  if (
    xTaskCreate(
      taskKontrol,
      "Task Kontrol",
      4096,
      NULL,
      2,
      NULL
    ) != pdPASS ||

    xTaskCreate(
      taskKomunikasi,
      "Task Komunikasi",
      8192,
      NULL,
      1,
      NULL
    ) != pdPASS ||

    xTaskCreate(
      taskSensorDHT,
      "Task Sensor DHT",
      4096,
      NULL,
      2,
      NULL
    ) != pdPASS ||

    xTaskCreate(
      taskSensorHujan,
      "Task Sensor Hujan",
      4096,
      NULL,
      2,
      NULL
    ) != pdPASS
  ) {

    Serial.println("Gagal membuat Task!");

    while (true) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }

  Serial.println(
    "4 Task dan 1 Queue berhasil dibuat"
  );
}

// ==========================================
// LOOP
// ==========================================

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
