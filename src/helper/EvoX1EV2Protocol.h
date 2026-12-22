#ifndef EVO_X1EV2_PROTOCOL_H
#define EVO_X1EV2_PROTOCOL_H
#include <stdint.h>
#include <stddef.h>

/* Wire format: little endian, fixed 288-byte request and response frames.
 * 0: magic, 4: version, 5: command, 6: sequence, 8: argument,
 * 12: length, 14: status, 16: payload (256 bytes), 284: frame CRC32. */
#define EVO_FRAME_SIZE 288
#define EVO_PAYLOAD_SIZE 256
#define EVO_MOTOR_PORTS 6
#define EVO_MOTOR_MASK 0x3fu
#define EVO_CAP_MOTOR_BATCH 1u
#define EVO_CAP_SLOW_DECAY 2u
#define EVO_DUTY_BRAKE INT32_MIN
#define EVO_PROTOCOL_VERSION 1
#define EVO_FRAME_MAGIC 0x32564f45u
enum EvoCommand { EVO_INFO=1, EVO_MOTOR=2, EVO_COUNTS=3, EVO_ZERO=4,
    EVO_STOP=5, EVO_CONFIRM=6, EVO_MOTOR_BATCH=7, EVO_SLOW_DECAY=8, EVO_UPDATE_BEGIN=16, EVO_UPDATE_DATA=17,
    EVO_UPDATE_COMMIT=18, EVO_UPDATE_ABORT=19 };
enum EvoStatus { EVO_OK=0, EVO_BAD_FRAME=1, EVO_BAD_ARGUMENT=2,
    EVO_BAD_STATE=3, EVO_FLASH_ERROR=4, EVO_BAD_IMAGE=5 };
static inline uint16_t evo_get16(const uint8_t *p) { return p[0] | ((uint16_t)p[1]<<8); }
static inline uint32_t evo_get32(const uint8_t *p) { return evo_get16(p) | ((uint32_t)evo_get16(p+2)<<16); }
static inline void evo_put16(uint8_t *p,uint16_t v) { p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8); }
static inline void evo_put32(uint8_t *p,uint32_t v) { evo_put16(p,(uint16_t)v);evo_put16(p+2,(uint16_t)(v>>16)); }
static inline uint32_t evo_crc_update(uint32_t crc,const uint8_t *p,size_t n) {
    while(n--) { crc^=*p++;for(unsigned i=0;i<8;i++) crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u); } return crc;
}
static inline uint32_t evo_crc(const uint8_t *p,size_t n) { return ~evo_crc_update(0xffffffffu,p,n); }
static inline int evo_frame_valid(const uint8_t *p) {
    return evo_get32(p)==EVO_FRAME_MAGIC && p[4]==EVO_PROTOCOL_VERSION &&
        evo_get16(p+12)<=EVO_PAYLOAD_SIZE && evo_get32(p+284)==evo_crc(p,284);
}
#endif
