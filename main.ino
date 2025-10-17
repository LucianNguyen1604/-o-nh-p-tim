#include <Wire.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <MAX30105.h>
#include "heartRate.h"

// Thong so WiFi va MQTT
const char* WIFI_SSID ="iphone";
const char* WIFI_PASSWORD = "1234567890";
const char* MQTT_SERVER = "demo.thingsboard.io";
const char* TOKEN = "1lyt1y1x96k5ozzmel5o";

WiFiClient espClient;
PubSubClient client(espClient);

// Chan ket noi
#define BUZZER_PIN 23  // Chan còi báo
#define SDA_PIN 21     // Chan I2C
#define SCL_PIN 22     // Chan I2C

Adafruit_MPU6050 mpu;       // Cam bien MPU6050
MAX30105 camBienNhipTim;     // Cam bien nhip tim

// Bien luu tru du lieu
float nhipTim = 0;
float mucCangThang = 0;
int rmssd = 0;
int demNhipTimBatThuong = 0;
bool phatHienNgonTay = false;

// Bien luu tru sai so hieu chinh
float offsetX = 0, offsetY = 0, offsetZ = 0;

// Bo loc trung binh dong cho gia toc
#define KICH_THUOC_BO_LOC 5
float lichSuGiaToc[KICH_THUOC_BO_LOC];
int chiSoGiaToc = 0;

void ketNoiWiFi() {
    Serial.println("Dang ket noi WiFi...");
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    
    int soLanThu = 0;
    while (WiFi.status() != WL_CONNECTED && soLanThu < 20) {
        delay(500);
        Serial.print(".");
        soLanThu++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nDa ket noi WiFi!");
        Serial.print("Dia chi IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("Ket noi WiFi that bai!");
    }
}

void ketNoiLaiMQTT() {
    if (!client.connected()) {
        Serial.println("Dang ket noi MQTT...");
        if (client.connect("ESP32_Client", TOKEN, NULL)) {
            Serial.println("Da ket noi MQTT thanh cong!");
        } else {
            Serial.print("Ket noi MQTT that bai, ma loi: ");
            Serial.println(client.state());
        }
    }
}

void setup() {
    Serial.begin(115200);
    Serial.println("Khoi dong he thong...");

    Wire.begin(SDA_PIN, SCL_PIN);
    Serial.println("Da khoi tao I2C");

    // Khoi tao cam bien nhip tim
    if (!camBienNhipTim.begin(Wire, I2C_SPEED_FAST)) {
        Serial.println("Khong tim thay cam bien nhip tim!");
        while (1);
    }
    camBienNhipTim.setup(0x1F, 4, 3, 100, 411, 4096);
    Serial.println("Da khoi tao cam bien nhip tim thanh cong!");

    // Khoi tao cam bien MPU6050
    if (!mpu.begin()) {
        Serial.println("Khong tim thay cam bien MPU6050!");
        while (1);
    }
    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    Serial.println("Da khoi tao cam bien MPU6050 thanh cong!");

    // Hieu chinh MPU6050
    Serial.println("Hieu chinh MPU6050, vui long giu thiet bi yen trong 5 giay...");
    delay(5000); // Cho nguoi dung dat thiet bi yen
    sensors_event_t a, g, temp;
    for (int i = 0; i < 10; i++) {
        mpu.getEvent(&a, &g, &temp);
        offsetX += a.acceleration.x;
        offsetY += a.acceleration.y;
        offsetZ += a.acceleration.z - 9.81; // Tru trong luc
        delay(100);
    }
    offsetX /= 10;
    offsetY /= 10;
    offsetZ /= 10;
    Serial.print("Sai so hieu chinh: X=");
    Serial.print(offsetX);
    Serial.print(", Y=");
    Serial.print(offsetY);
    Serial.print(", Z=");
    Serial.println(offsetZ);
    Serial.println("Hieu chinh MPU6050 hoan tat!");

    // Khoi tao bo loc trung binh dong
    for (int i = 0; i < KICH_THUOC_BO_LOC; i++) {
        lichSuGiaToc[i] = 0;
    }

    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, HIGH);
    ketNoiWiFi();
    client.setServer(MQTT_SERVER, 1883);
}

void loop() {
    // Kiem tra ket noi WiFi
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("Mat ket noi WiFi, dang thu ket noi lai...");
        ketNoiWiFi();
    }

    // Kiem tra ket noi MQTT
    if (WiFi.status() == WL_CONNECTED) {
        ketNoiLaiMQTT();
        client.loop();
    }

    // Doc gia tri IR tu cam bien
    int32_t giaTriIR = camBienNhipTim.getIR();
    Serial.print("Gia tri IR: ");
    Serial.println(giaTriIR);

    String duLieu;
    // Kiem tra co du lieu nhip tim hay khong
    if (giaTriIR < NGUONG_IR_TOI_THIEU) {
        // Khong co du lieu nhip tim
        Serial.println("Khong co du lieu nhip tim");
        demNhipTimBatThuong = 0; // Reset bien dem khi khong co du lieu
        return;
    } else {
        // Co du lieu nhip tim, xu ly day du
        // Doc trang thai hoat dong tu MPU6050
        sensors_event_t a, g, temp;
        mpu.getEvent(&a, &g, &temp);
        // Bu tru sai so hieu chinh
        float accelX = a.acceleration.x - offsetX;
        float accelY = a.acceleration.y - offsetY;
        float accelZ = a.acceleration.z - offsetZ;
        float giaTocTong = sqrt(accelX * accelX + accelY * accelY + accelZ * accelZ);

        // Bo loc trung binh dong cho gia toc
        lichSuGiaToc[chiSoGiaToc % KICH_THUOC_BO_LOC] = giaTocTong;
        chiSoGiaToc++;
        float giaTocTrungBinh = 0;
        for (int i = 0; i < KICH_THUOC_BO_LOC; i++) {
            giaTocTrungBinh += lichSuGiaToc[i];
        }
        giaTocTrungBinh /= KICH_THUOC_BO_LOC;

        String trangThai;
        if (giaTocTrungBinh < 10.5) { // Tang nguong nghi ngoi len 10.5
            trangThai = "Nghi ngoi";
        } else if (giaTocTrungBinh < 13.0) { // Tang nguong van dong nhe len 13.0
            trangThai = "Van dong nhe";
        } else {
            trangThai = "Van dong manh";
        }

        // Xu ly du lieu nhip tim
        camBienNhipTim.check();
        if (camBienNhipTim.available()) {
            capNhatNhipTim();
            nhipTim = layNhipTim();
            rmssd = layRMSSD();
            mucCangThang = tinhMucCangThangTheoPhanTram(rmssd);

            Serial.print("Nhip tim: ");
            Serial.print(nhipTim);
            Serial.print(" bpm | RMSSD: ");
            Serial.print(rmssd);
            Serial.print(" | Muc cang thang: ");
            Serial.println(mucCangThang);
            Serial.println("%");
        } else {
            nhipTim = 0;
            rmssd = 0;
            mucCangThang = 0;
        }

        // Kiem tra nhip tim bat thuong dua tren trang thai hoat dong
        bool nhipTimBatThuong = false;
        if (trangThai == "Nghi ngoi") {
            if (nhipTim < 60 || nhipTim > 100) {
                nhipTimBatThuong = true;
            }
        } else if (trangThai == "Van dong nhe") {
            if (nhipTim < 60 || nhipTim > 120) {
                nhipTimBatThuong = true;
            }
        } else if (trangThai == "Van dong manh") {
            if (nhipTim < 120 || nhipTim > 145) {
                nhipTimBatThuong = true;
            }
        }

        // Chi kich hoat coi khi co du lieu nhip tim va nhip tim bat thuong
        if (nhipTimBatThuong && nhipTim > 0) {
            demNhipTimBatThuong++;
            if (demNhipTimBatThuong >= 3) {
                digitalWrite(BUZZER_PIN, LOW);
                delay(500);
                digitalWrite(BUZZER_PIN, HIGH);
                demNhipTimBatThuong = 0; // Reset sau khi keu coi
                Serial.println("Canh bao: Nhip tim bat thuong!");
            }
        } else {
            demNhipTimBatThuong = 0;
        }

        // Xac dinh trang thai cang thang
        String trangThaiCangThang;
        if (rmssd < 25) {
            trangThaiCangThang = "Cang thang cao";        
        } else if (rmssd < 50) {
            trangThaiCangThang = "Cang thang trung binh"; 
        } else if (rmssd < 70) {
            trangThaiCangThang = "Cang thang thap";       
        } else {
            trangThaiCangThang = "Thu gian";              
        }


        // Tao du lieu gui len ThingsBoard
        duLieu = "{";
        duLieu += "\"heart_rate\": " + String(nhipTim) + ",";
        duLieu += "\"rmssd\": " + String(rmssd) + ",";
        duLieu += "\"stress_level\": \"" + String((int)mucCangThang) + "%\",";
        duLieu += "\"stress_status\": \"" + trangThaiCangThang + "\",";
        duLieu += "\"trang_thai_co_the\": \"" + trangThai + "\"";
        duLieu += "}";
    }

    Serial.println("Dang gui du lieu len ThingsBoard:");
    Serial.println(duLieu);

    if (client.connected()) {
        client.publish("v1/devices/me/telemetry", duLieu.c_str());
    } else {
        Serial.println("Khong gui duoc du lieu do mat ket noi MQTT");
    }

    delay(1000);
}