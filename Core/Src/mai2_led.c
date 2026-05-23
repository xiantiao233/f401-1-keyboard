#include "mai2_led.h"
#include <string.h>
#include "usbd_def.h"
#include "usbd_cdc_acm.h"

// --- 外部依赖声明 ---
extern USBD_HandleTypeDef hUsbDevice;
extern void WS2812_SetButtonTarget(uint8_t index, uint8_t r, uint8_t g, uint8_t b, uint8_t speed);
extern void WS2812_Send(void);

// --- 协议与常量定义 ---
#define SYNC_BYTE       0xE0
#define MARKER_BYTE     0xD0
#define MAX_TX_BUF_SIZE 128   // 增大缓冲区：防止大量数据触发逃逸字符时导致 64 字节溢出
#define MAX_BUTTONS     8     // 最大按钮数量，用于越界保护

static PacketReq req;
static PacketAck ack;

// --- 接收状态机变量 ---
static uint8_t r_len = 0;
static uint8_t checksum = 0;
static uint8_t escape_flag = 0;

// 8按钮缓存池
uint8_t dummyEEPRom[MAX_BUTTONS] = {0};


// --- 初始化 ACK ---
static void ack_init(uint8_t length, uint8_t status, uint8_t report) {
    ack.dstNodeID = req.srcNodeID;
    ack.srcNodeID = req.dstNodeID;
    ack.length = 3 + length;
    ack.status = status;
    ack.command = req.command;
    ack.report = report;
}

// --- 发送 ACK 到 USB CDC ---
static void packet_write(void) {
    if (ack.command == 0) return;

    uint8_t tx_buf[MAX_TX_BUF_SIZE]; // 发送缓冲区
    uint8_t tx_idx = 0;
    uint8_t tx_checksum = 0;

    tx_buf[tx_idx++] = SYNC_BYTE;

    // 遍历数据并计算校验和、处理逃逸字符
    for (uint8_t w_len = 0; w_len < ack.length + 3; w_len++) {
        uint8_t w = ack.buffer[w_len];
        tx_checksum += w;

        // 逃逸处理，同时确保不会超出缓冲区上限
        if (w == SYNC_BYTE || w == MARKER_BYTE) {
            if (tx_idx >= MAX_TX_BUF_SIZE - 3) break; // 防止极限情况溢出
            tx_buf[tx_idx++] = MARKER_BYTE;
            tx_buf[tx_idx++] = w - 1;
        } else {
            if (tx_idx >= MAX_TX_BUF_SIZE - 2) break; // 防止极限情况溢出
            tx_buf[tx_idx++] = w;
        }
    }
    tx_buf[tx_idx++] = tx_checksum;

    // 调用 STM32 HAL USB CDC 发送函数
    // 注意：如果是高频发送，最好在发送前检测 CDC 状态是否为 BUSY
    USBD_CDC_SetTxBuffer(0, &hUsbDevice, tx_buf, tx_idx);
    USBD_CDC_TransmitPacket(0, &hUsbDevice);

    ack.command = 0; // 清空指令状态
}


// --- 执行具体的指令逻辑 ---
static void execute_command(uint8_t cmd) {
    switch (cmd) {
        case AckStatus_SumError:
            ack_init(0, AckStatus_SumError, 0);
            break;

        case 0x31: // SetLedGs8Bit (立即变色)
            if (req.index < MAX_BUTTONS) { // 【优化】增加越界保护
                WS2812_SetButtonTarget(req.index, req.color[0], req.color[1], req.color[2], 255);
            }
            ack_init(0, AckStatus_Ok, AckReport_Ok);
            break;

        case 0x32: // SetLedGs8BitMulti (不带渐变)
            // 【优化】增加越界保护 i < MAX_BUTTONS，防止上位机发错数据导致内存奔溃
            for (uint8_t i = req.start; i <= req.end && i < MAX_BUTTONS; i++) {
                WS2812_SetButtonTarget(i, req.Multi_color[0], req.Multi_color[1], req.Multi_color[2], 255);
            }
            ack_init(0, AckStatus_Ok, AckReport_Ok);
            break;

        case 0x33: // SetLedGs8BitMultiFade (支持渐变)
            {
                uint8_t scaled_speed = req.speed >> 2;
                if (scaled_speed == 0) scaled_speed = 1;

                // 【优化】增加越界保护
                for (uint8_t i = req.start; i <= req.end && i < MAX_BUTTONS; i++) {
                    WS2812_SetButtonTarget(i, req.Multi_color[0], req.Multi_color[1], req.Multi_color[2], scaled_speed);
                }
            }
            ack_init(0, AckStatus_Ok, AckReport_Ok);
            break;

        case 0x39: // SetLedFet
        case 0x3C: // SetLedGsUpdate
            if (cmd == 0x3C) {
                WS2812_Send();
            }
            ack_init(0, AckStatus_Ok, AckReport_Ok);
            break;

        case 0x7B: // SetEEPRom
            if(req.Set_adress < MAX_BUTTONS) dummyEEPRom[req.Set_adress] = req.writeData;
            ack_init(0, AckStatus_Ok, AckReport_Ok);
            break;

        case 0x7C: // GetEEPRom
            if(req.Get_adress < MAX_BUTTONS) {
                ack.eepData = dummyEEPRom[req.Get_adress];
            } else {
                ack.eepData = 0; // 越界给默认值
            }
            ack_init(1, AckStatus_Ok, AckReport_Ok);
            break;

        case 0xF0: // GetBoardInfo
            // 【优化】使用 sizeof 防止数组越界
            memset(ack.boardNo, 0, sizeof(ack.boardNo));
            memcpy(ack.boardNo, "15070-04", 8);
            ack.firmRevision = 0xA0;
            ack_init(10, AckStatus_Ok, AckReport_Ok);
            break;

        case 0xF1: // GetBoardStatus
            ack.timeoutStat = 0; ack.timeoutSec = 1; ack.pwmIo = 0; ack.fetTimeout = 0;
            ack_init(4, AckStatus_Ok, AckReport_Ok);
            break;

        case 0xF2: // GetFirmSum
            ack.sum_upper = 0; ack.sum_lower = 0;
            ack_init(2, AckStatus_Ok, AckReport_Ok);
            break;

        case 0xF3: // GetProtocolVersion
            ack.appliMode = 1; ack.major = 1; ack.minor = 1;
            ack_init(3, AckStatus_Ok, AckReport_Ok);
            break;

        case 0x7D: // SetEnableResponse
        case 0x7E: // SetDisableResponse
        default:
            ack_init(0, AckStatus_Ok, AckReport_Ok);
            break;
    }

    packet_write();
}

// --- 接收数据流解析器 ---
void Mai2LED_ProcessStream(uint8_t *Buf, uint32_t Len) {
    for (uint32_t i = 0; i < Len; i++) {
        uint8_t r = Buf[i];

        if (r == SYNC_BYTE) {
            r_len = 0;
            checksum = 0;
            escape_flag = 0;
            continue;
        }

        if (r == MARKER_BYTE) {
            escape_flag = 1;
            continue;
        }

        if (escape_flag) {
            r++;
            escape_flag = 0;
        }

        // 【致命 Bug 修复】只有 r_len >= 3 时，req.length (映射到 req.buffer[2]) 才是有效值。
        // 如果不加 r_len >= 3，会导致读取到上一包的长度脏数据，造成提前截断引发 checksum 错误。
        if (r_len >= 3 && r_len == req.length + 3) {
            if (checksum == r) { // 此时的 r 是校验和字节
                execute_command(req.command);
            } else {
                execute_command(AckStatus_SumError);
            }
            r_len = 0; // 处理完毕，重置状态
            continue;
        }

        // 防止缓冲区溢出保护
        if (r_len < sizeof(req.buffer)) {
            req.buffer[r_len++] = r;
            checksum += r;
        } else {
            // 包长度溢出异常，放弃当前包，等待下一个 SYNC_BYTE
            r_len = 0;
        }
    }
}
