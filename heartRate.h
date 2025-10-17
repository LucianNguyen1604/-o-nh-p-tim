#ifndef HEART_RATE_H
#define HEART_RATE_H

#include <MAX30105.h>
#include <Arduino.h>

extern MAX30105 camBienNhipTim;

#define MAX_HISTORY 100
#define KICH_THUOC_TRUNG_BINH 10
#define NGUONG_IR_TOI_THIEU 10000
#define HE_SO_NGUONG_DINH 0.1
#define KICH_THUOC_LICH_SU_NHIP_TIM 10

int32_t boDemIR[MAX_HISTORY];
int boDemTrungBinh[KICH_THUOC_TRUNG_BINH];
int chiSoBoDem = 0;
int chiSoTrungBinh = 0;
unsigned long thoiGianDinh[MAX_HISTORY];
int chiSoDinh = 0;
float lichSuNhipTim[KICH_THUOC_LICH_SU_NHIP_TIM];
int chiSoNhipTim = 0;

extern float nhipTim;

void capNhatNhipTim() {
    int32_t giaTriIR = camBienNhipTim.getIR();

    if (giaTriIR < NGUONG_IR_TOI_THIEU) {
        Serial.println("IR qua thap, khong phat hien tin hieu!");
        chiSoDinh = 0;
        chiSoNhipTim = 0;
        for (int i = 0; i < KICH_THUOC_LICH_SU_NHIP_TIM; i++) {
            lichSuNhipTim[i] = 0;
        }
        return;
    }

    // Tính trung bình động
    boDemTrungBinh[chiSoTrungBinh % KICH_THUOC_TRUNG_BINH] = giaTriIR;
    chiSoTrungBinh++;

    int32_t trungBinh = 0;
    for (int i = 0; i < KICH_THUOC_TRUNG_BINH; i++) {
        trungBinh += boDemTrungBinh[i];
    }
    trungBinh /= KICH_THUOC_TRUNG_BINH;

    boDemIR[chiSoBoDem % MAX_HISTORY] = trungBinh;
    chiSoBoDem++;

    static int32_t giaTriIRCU = 0;
    static unsigned long dinhCuoi = 0;
    static int32_t trungBinhDaiHan = trungBinh;

    // Tính ngưỡng động
    trungBinhDaiHan = (trungBinhDaiHan * 0.9) + (trungBinh * 0.1);
    int32_t nguongDinh = trungBinhDaiHan + (trungBinhDaiHan * HE_SO_NGUONG_DINH);

    // Phát hiện đỉnh cải tiến
    static bool dangLen = true; // Theo dõi trạng thái tăng/giảm của tín hiệu
    if (trungBinh > giaTriIRCU) {
        dangLen = true; // Tín hiệu đang tăng
    } else if (trungBinh < giaTriIRCU && dangLen && trungBinh > nguongDinh) {
        // Phát hiện đỉnh khi tín hiệu bắt đầu giảm sau khi tăng và vượt ngưỡng
        unsigned long thoiGianHienTai = millis();
        if (thoiGianHienTai - dinhCuoi > 300) { // Giữ ngưỡng 300ms
            thoiGianDinh[chiSoDinh % MAX_HISTORY] = thoiGianHienTai;
            chiSoDinh++;
            if (chiSoDinh >= MAX_HISTORY) chiSoDinh = 0; // Reset nếu mảng đầy
            dinhCuoi = thoiGianHienTai;
            Serial.print("Phat hien dinh IR, thoi gian: ");
            Serial.println(thoiGianHienTai);
        }
        dangLen = false; // Chuyển sang trạng thái giảm
    }
    giaTriIRCU = trungBinh;
}

float layNhipTim() {
    int32_t giaTriIR = camBienNhipTim.getIR();
    if (giaTriIR < NGUONG_IR_TOI_THIEU || chiSoDinh < 2) {
        Serial.println("Chua du du lieu de tinh nhip tim!");
        return 0;
    }

    // Kiểm tra tín hiệu IR ổn định
    static int32_t lichSuIR[KICH_THUOC_TRUNG_BINH];
    static int chiSoIR = 0;
    lichSuIR[chiSoIR % KICH_THUOC_TRUNG_BINH] = giaTriIR;
    chiSoIR++;
    
    float trungBinhIR = 0;
    for (int i = 0; i < min(chiSoIR, KICH_THUOC_TRUNG_BINH); i++) {
        trungBinhIR += lichSuIR[i];
    }
    trungBinhIR /= min(chiSoIR, KICH_THUOC_TRUNG_BINH);

    float doLechChuanIR = 0;
    for (int i = 0; i < min(chiSoIR, KICH_THUOC_TRUNG_BINH); i++) {
        doLechChuanIR += (lichSuIR[i] - trungBinhIR) * (lichSuIR[i] - trungBinhIR);
    }
    doLechChuanIR = sqrt(doLechChuanIR / min(chiSoIR, KICH_THUOC_TRUNG_BINH));
    if (doLechChuanIR > 5000) {
        Serial.println("Tin hieu IR khong on dinh, bo qua tinh nhip tim!");
        return 0;
    }

    // Tính khoảng RR từ các đỉnh hợp lệ
    unsigned long khoangThoiGian = thoiGianDinh[(chiSoDinh - 1) % MAX_HISTORY] - thoiGianDinh[(chiSoDinh - 2) % MAX_HISTORY];
    float bpm = 60000.0 / khoangThoiGian;
    if (bpm < 30 || bpm > 200) {
        Serial.println("Nhip tim khong hop le!");
        return 0;
    }

    // Làm mượt dữ liệu
    lichSuNhipTim[chiSoNhipTim % KICH_THUOC_LICH_SU_NHIP_TIM] = bpm;
    chiSoNhipTim++;
    float trungBinhBpm = 0;
    int soLuong = min(chiSoNhipTim, KICH_THUOC_LICH_SU_NHIP_TIM);
    for (int i = 0; i < soLuong; i++) {
        trungBinhBpm += lichSuNhipTim[i];
    }
    trungBinhBpm /= soLuong;

    float doLechChuanBpm = 0;
    for (int i = 0; i < soLuong; i++) {
        doLechChuanBpm += (lichSuNhipTim[i] - trungBinhBpm) * (lichSuNhipTim[i] - trungBinhBpm);
    }
    doLechChuanBpm = sqrt(doLechChuanBpm / soLuong);
    if (doLechChuanBpm > 15) {
        Serial.println("Do lech chuan nhip tim qua lon, bo qua!");
        return 0;
    }

    return trungBinhBpm;
}

int layRMSSD() {
    int32_t giaTriIR = camBienNhipTim.getIR();
    if (giaTriIR < NGUONG_IR_TOI_THIEU || chiSoDinh < 3) {
        Serial.println("Chua du du lieu de tinh RMSSD!");
        return 0;
    }

    float tongBinhPhuongSaiLech = 0;
    int soLuong = min(chiSoDinh - 1, MAX_HISTORY - 1);
    for (int i = 1; i < soLuong; i++) {
        float khoangRR = thoiGianDinh[i % MAX_HISTORY] - thoiGianDinh[(i - 1) % MAX_HISTORY];
        float khoangRRTiepTheo = thoiGianDinh[(i + 1) % MAX_HISTORY] - thoiGianDinh[i % MAX_HISTORY];
        float saiLech = khoangRR - khoangRRTiepTheo;
        tongBinhPhuongSaiLech += saiLech * saiLech;
    }

    float rmssd = sqrt(tongBinhPhuongSaiLech / (soLuong - 1));
    return (int)rmssd;
}

float tinhMucCangThangTheoPhanTram(int rmssd) {
    if (rmssd < 0) rmssd = 0;
    if (rmssd > 100) rmssd = 100;

    if (rmssd < 25) {
        return 100 - (rmssd * (20.0f / 25));
    } else if (rmssd < 50) {
        return 79 - ((rmssd - 25) * (29.0f / 25));
    } else if (rmssd < 70) {
        return 49 - ((rmssd - 50) * (29.0f / 20));
    } else {
        return 19 - ((rmssd - 70) * (19.0f / 30));
    }
}

#endif