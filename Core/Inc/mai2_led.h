#ifndef MAI2_LED_H
#define MAI2_LED_H

#include <stdint.h>

// 状态和命令枚举 (从你的头文件移植)
enum {
  AckStatus_Ok = 0x01,
  AckStatus_SumError = 0x02,
  AckReport_Ok = 0x01
};

#pragma pack(push, 1) // 必须确保1字节对齐，防止ARM编译器自动优化内存对齐导致结构体错位
typedef union {
  uint8_t buffer[39];
  struct {
    struct {
      uint8_t dstNodeID;
      uint8_t srcNodeID;
      uint8_t length;
      uint8_t command;
    };
    union {
      uint8_t timeout;
      struct { uint8_t index; uint8_t color[3]; };
      struct { uint8_t start; uint8_t end; uint8_t skip; uint8_t Multi_color[3]; uint8_t speed; };
      struct { uint8_t BodyLed; uint8_t ExtLed; uint8_t SideLed; };
      struct { uint8_t Set_adress; uint8_t writeData; };
      uint8_t Get_adress;
      uint8_t Direct_color[11][3];
    };
  };
} PacketReq;

typedef union {
  uint8_t buffer[12];
  struct {
    struct {
      uint8_t dstNodeID;
      uint8_t srcNodeID;
      uint8_t length;
      uint8_t status;
      uint8_t command;
      uint8_t report;
    };
    union {
      uint8_t eepData;
      struct { uint8_t boardNo[9]; uint8_t firmRevision; };
      struct { uint8_t timeoutStat; uint8_t timeoutSec; uint8_t pwmIo; uint8_t fetTimeout; };
      struct { uint8_t sum_upper; uint8_t sum_lower; };
      struct { uint8_t appliMode; uint8_t major; uint8_t minor; };
    };
  };
} PacketAck;
#pragma pack(pop)

void Mai2LED_ProcessStream(uint8_t *Buf, uint32_t Len);

#endif
