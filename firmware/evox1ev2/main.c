#include <string.h>
#include <limits.h>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "boot/picobin.h"
#include "boot/picoboot.h"
#include "boot/bootrom_constants.h"
#include "hardware/spi.h"
#include "hardware/dma.h"
#include "hardware/pwm.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "EvoX1EV2Protocol.h"

#define READY 29
#define NSLEEP 28
#define SLOT_SIZE (1020u*1024u)
#define SLOT_A 4096u
#define SLOT_B (1024u*1024u)
static const uint8_t power_pins[6][2]={{4,5},{6,7},{12,13},{14,15},{24,25},{26,27}};
static const uint8_t tach_pins[6][2]={{10,11},{8,9},{18,19},{16,17},{20,21},{22,23}};
static volatile uint32_t counts[6];
static uint8_t encoder_state[6];
static uint64_t last_command;
static bool update_active, reboot_pending, confirmed, slow_decay;
static uint32_t target_offset, image_size, image_crc, received, running_crc;
static uint8_t first_sector[4096] __attribute__((aligned(4)));
static uint8_t workarea[4096] __attribute__((aligned(4)));
static int rx_dma,tx_dma;

static void stop_motors(void) {
    gpio_put(NSLEEP,0);
    for(unsigned i=0;i<6;i++) for(unsigned j=0;j<2;j++) pwm_set_gpio_level(power_pins[i][j],0);
}
static void lease_check(void) {
    if(confirmed) watchdog_update();
    if(time_us_64()-last_command>500000u) stop_motors();
}
static void encoder_irq(uint gpio,uint32_t events) {
    (void)events;
    static const int8_t quadrature[16]={0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};
    for(unsigned i=0;i<6;i++) if(gpio==tach_pins[i][0] || gpio==tach_pins[i][1]) {
        uint8_t next=(gpio_get(tach_pins[i][0])<<1)|gpio_get(tach_pins[i][1]);
        counts[i]+=(uint32_t)quadrature[(encoder_state[i]<<2)|next];encoder_state[i]=next;
    }
}
static void motors_init(void) {
    gpio_init(NSLEEP);gpio_set_dir(NSLEEP,GPIO_OUT);gpio_put(NSLEEP,0);
    for(unsigned i=0;i<6;i++) {
        for(unsigned j=0;j<2;j++) {
            unsigned pin=power_pins[i][j];gpio_set_function(pin,GPIO_FUNC_PWM);
            unsigned slice=pwm_gpio_to_slice_num(pin);pwm_set_wrap(slice,4095);pwm_set_clkdiv(slice,1.5f);pwm_set_gpio_level(pin,0);pwm_set_enabled(slice,true);
            gpio_init(tach_pins[i][j]);gpio_set_dir(tach_pins[i][j],GPIO_IN);gpio_pull_up(tach_pins[i][j]);
        }
        encoder_state[i]=(gpio_get(tach_pins[i][0])<<1)|gpio_get(tach_pins[i][1]);
    }
    gpio_set_irq_enabled_with_callback(tach_pins[0][0],GPIO_IRQ_EDGE_RISE|GPIO_IRQ_EDGE_FALL,true,encoder_irq);
    for(unsigned i=0;i<6;i++) for(unsigned j=0;j<2;j++) gpio_set_irq_enabled(tach_pins[i][j],GPIO_IRQ_EDGE_RISE|GPIO_IRQ_EDGE_FALL,true);
}
/* Two full-duplex CS transactions per command: request while READY=0,
 * response while READY=1. The master must wait for each transition. */
static bool transfer(const uint8_t *tx,uint8_t *rx,bool response) {
    spi_init(spi0,1000000);spi_set_format(spi0,8,SPI_CPOL_0,SPI_CPHA_0,SPI_MSB_FIRST);spi_set_slave(spi0,true);
    dma_channel_config rc=dma_channel_get_default_config(rx_dma),tc=dma_channel_get_default_config(tx_dma);
    channel_config_set_transfer_data_size(&rc,DMA_SIZE_8);channel_config_set_read_increment(&rc,false);channel_config_set_write_increment(&rc,true);channel_config_set_dreq(&rc,spi_get_dreq(spi0,false));
    channel_config_set_transfer_data_size(&tc,DMA_SIZE_8);channel_config_set_read_increment(&tc,true);channel_config_set_write_increment(&tc,false);channel_config_set_dreq(&tc,spi_get_dreq(spi0,true));
    dma_channel_configure(rx_dma,&rc,rx,&spi_get_hw(spi0)->dr,EVO_FRAME_SIZE,false);
    dma_channel_configure(tx_dma,&tc,&spi_get_hw(spi0)->dr,tx,EVO_FRAME_SIZE,false);
    dma_start_channel_mask((1u<<rx_dma)|(1u<<tx_dma));gpio_put(READY,response);
    uint64_t start=time_us_64();
    while(dma_channel_is_busy(rx_dma)) {
        lease_check();
        if(!response && dma_channel_hw_addr(rx_dma)->transfer_count==EVO_FRAME_SIZE) start=time_us_64();
        if(time_us_64()-start>2000000u) { dma_channel_abort(rx_dma);dma_channel_abort(tx_dma);spi_deinit(spi0);gpio_put(READY,0);return false; }
        tight_loop_contents();
    }
    dma_channel_wait_for_finish_blocking(tx_dma);
    while(spi_is_busy(spi0)) tight_loop_contents();
    gpio_put(READY,0);return true;
}
static int flash_op(unsigned op,uint32_t address,uint32_t size,uint8_t *data) {
    cflash_flags_t flags={.flags=(op<<CFLASH_OP_LSB)|(CFLASH_SECLEVEL_VALUE_SECURE<<CFLASH_SECLEVEL_LSB)|(CFLASH_ASPACE_VALUE_STORAGE<<CFLASH_ASPACE_LSB)};
    /* The encoder interrupt runs from flash, which is unreadable meanwhile. */
    uint32_t saved=save_and_disable_interrupts();
    int result=rom_flash_op(flags,XIP_BASE+address,size,data);
    restore_interrupts(saved);
    return result;
}
static bool inactive_slot(uint32_t *offset) {
    boot_info_t info;resident_partition_t partition;
    if(!rom_get_boot_info(&info) || (info.partition!=0 && info.partition!=1)) return false;
    if(rom_get_uf2_target_partition(workarea,sizeof(workarea),0xe48bff59u,&partition)<0) return false;
    uint32_t first=(partition.permissions_and_location&PICOBIN_PARTITION_LOCATION_FIRST_SECTOR_BITS)>>PICOBIN_PARTITION_LOCATION_FIRST_SECTOR_LSB;
    uint32_t last=(partition.permissions_and_location&PICOBIN_PARTITION_LOCATION_LAST_SECTOR_BITS)>>PICOBIN_PARTITION_LOCATION_LAST_SECTOR_LSB;
    *offset=first*4096u;
    return (last-first+1)*4096u==SLOT_SIZE && *offset==(info.partition==0?SLOT_B:SLOT_A);
}
static void apply_duty(unsigned i,int32_t duty) {
    /* DRV8833 inputs: one high drives, both low coast, both high brake.
     * Fast decay: driving input pulsed, other low (coasts between pulses).
     * Slow decay: driving input high, other pulsed (brakes between pulses).
     * Zero coasts in both modes. Both inputs share a PWM slice, so one write
     * changes them together at the end of the PWM period. */
    uint16_t level[2]={0,0};
    if(duty==INT32_MIN) level[0]=level[1]=4096;
    else if(duty) {
        unsigned drive=duty<0;uint16_t size=(uint16_t)(duty<0?-duty:duty);
        if(slow_decay) { level[drive]=4096;level[!drive]=(uint16_t)(4096-size); }
        else level[drive]=size;
    }
    pwm_set_both_levels(pwm_gpio_to_slice_num(power_pins[i][0]),level[0],level[1]);
}
static void snapshot_counts(uint8_t *reply) {
    uint32_t saved=save_and_disable_interrupts();
    for (unsigned i=0; i<EVO_MOTOR_PORTS; ++i) evo_put32(reply+4*i,counts[i]);
    restore_interrupts(saved);
}
static unsigned command(const uint8_t *request,uint8_t *reply) {
    uint8_t cmd=request[5];uint32_t arg=evo_get32(request+8);uint16_t len=evo_get16(request+12);const uint8_t *data=request+16;
    if(!evo_frame_valid(request)) return EVO_BAD_FRAME;
    if(cmd==EVO_INFO && len==0) {
        evo_put32(reply,EVO_FIRMWARE_VERSION);reply[4]=6;reply[5]=4;
        boot_info_t info;if(rom_get_boot_info(&info)) reply[6]=(uint8_t)info.partition;
        reply[8]=EVO_CAP_MOTOR_BATCH|EVO_CAP_SLOW_DECAY;reply[9]=slow_decay;reply[7]=confirmed;return EVO_OK;
    }
    if(cmd==EVO_STOP && len==0) { stop_motors();return EVO_OK; }
    if(cmd==EVO_COUNTS && len==0) {
        snapshot_counts(reply);return EVO_OK;
    }
    if(cmd==EVO_MOTOR_BATCH) {
        if(update_active) return EVO_BAD_STATE;
        if(!arg || (arg & ~EVO_MOTOR_MASK) || len!=4u*(unsigned)__builtin_popcount(arg))
            return EVO_BAD_ARGUMENT;
        int32_t duties[EVO_MOTOR_PORTS];
        unsigned offset=0;
        for(unsigned i=0;i<EVO_MOTOR_PORTS;++i) {
            if(!(arg & (1u<<i))) continue;
            int32_t duty=(int32_t)evo_get32(data+offset);
            if(duty!=EVO_DUTY_BRAKE && (duty < -4095 || duty > 4095)) return EVO_BAD_ARGUMENT;
            duties[i]=duty;
            offset+=4;
        }
        for(unsigned i=0;i<EVO_MOTOR_PORTS;++i)
            if(arg & (1u<<i)) apply_duty(i,duties[i]);
        gpio_put(NSLEEP,1);
        snapshot_counts(reply);
        return EVO_OK;
    }
    /* Off after every reset. Takes effect with each port's next duty. */
    if(cmd==EVO_SLOW_DECAY && len==0 && !update_active) {
        if(arg>1) return EVO_BAD_ARGUMENT;
        slow_decay=arg!=0;return EVO_OK;
    }
    if(cmd==EVO_ZERO && len==0 && arg>=1 && arg<=6 && !update_active) {
        uint32_t saved=save_and_disable_interrupts();counts[arg-1]=0;restore_interrupts(saved);return EVO_OK;
    }
    if(cmd==EVO_MOTOR && len==4 && arg>=1 && arg<=6 && !update_active) {
        int32_t duty=(int32_t)evo_get32(data);
        if(duty!=INT32_MIN && (duty < -4095 || duty>4095)) return EVO_BAD_ARGUMENT;
        unsigned i=arg-1;
        apply_duty(i,duty);
        gpio_put(NSLEEP,1);return EVO_OK;
    }
    if(cmd==EVO_CONFIRM && len==0 && !update_active) {
        if(confirmed) return EVO_OK;
        stop_motors();if(rom_explicit_buy(workarea,sizeof(workarea))<0) return EVO_FLASH_ERROR;
        confirmed=true;watchdog_enable(1000,true);return EVO_OK;
    }
    if(cmd==EVO_UPDATE_ABORT && len==0) { update_active=false;stop_motors();return EVO_OK; }
    if(cmd==EVO_UPDATE_BEGIN && len==8 && !update_active) {
        stop_motors();uint32_t size=evo_get32(data);
        if(!confirmed) return EVO_BAD_STATE;
        if(size<4096 || size>SLOT_SIZE || size%256) return EVO_BAD_ARGUMENT;
        if(!inactive_slot(&target_offset)) return EVO_BAD_STATE;
        if(flash_op(CFLASH_OP_VALUE_ERASE,target_offset,4096,NULL)<0) return EVO_FLASH_ERROR;
        image_size=size;image_crc=evo_get32(data+4);received=0;running_crc=0xffffffffu;update_active=true;return EVO_OK;
    }
    if(cmd==EVO_UPDATE_DATA && update_active && len==256 && arg==received && received+256<=image_size) {
        if(received && received%4096==0 && flash_op(CFLASH_OP_VALUE_ERASE,target_offset+received,4096,NULL)<0) {update_active=false;return EVO_FLASH_ERROR;}
        if(received<4096) memcpy(first_sector+received,data,256);
        else {
            uint8_t page[256] __attribute__((aligned(4)));memcpy(page,data,256);
            if(flash_op(CFLASH_OP_VALUE_PROGRAM,target_offset+received,256,page)<0) {update_active=false;return EVO_FLASH_ERROR;}
            memset(page,0,256);
            if(flash_op(CFLASH_OP_VALUE_READ,target_offset+received,256,page)<0 || memcmp(page,data,256)) {update_active=false;return EVO_FLASH_ERROR;}
        }
        running_crc=evo_crc_update(running_crc,data,256);received+=256;return EVO_OK;
    }
    if(cmd==EVO_UPDATE_COMMIT && update_active && len==0 && received==image_size) {
        update_active=false;
        if(~running_crc!=image_crc) return EVO_BAD_IMAGE;
        /* This build's IMAGE_DEF must be ARM Secure / RP2350 / TBYB.
         * Withhold the entire first sector; its IMAGE_DEF is beyond page 0. */
        int header_page=-1;
        for(unsigned i=0;i+28<=4096;i+=4) {
            if(evo_get32(first_sector+i)==0xffffded3u && evo_get32(first_sector+i+4)==0x90210142u &&
               evo_get32(first_sector+i+24)==0xab123579u && i%256+28<=256) { header_page=(int)(i&~255u);break; }
        }
        if(header_page<0) return EVO_BAD_IMAGE;
        for(unsigned i=0;i<4096;i+=256) {
            if((int)i!=header_page && flash_op(CFLASH_OP_VALUE_PROGRAM,target_offset+i,256,first_sector+i)<0) return EVO_FLASH_ERROR;
        }
        if(flash_op(CFLASH_OP_VALUE_PROGRAM,target_offset+(uint32_t)header_page,256,first_sector+header_page)<0) return EVO_FLASH_ERROR;
        uint8_t page[256] __attribute__((aligned(4)));
        for(unsigned i=0;i<4096;i+=256) {
            if(flash_op(CFLASH_OP_VALUE_READ,target_offset+i,256,page)<0 || memcmp(page,first_sector+i,256)) return EVO_FLASH_ERROR;
        }
        reboot_pending=true;return EVO_OK;
    }
    return EVO_BAD_STATE;
}
int main(void) {
    motors_init();gpio_init(READY);gpio_set_dir(READY,GPIO_OUT);gpio_put(READY,0);
    for(unsigned pin=0;pin<4;pin++) gpio_set_function(pin,GPIO_FUNC_SPI);
    rx_dma=dma_claim_unused_channel(true);tx_dma=dma_claim_unused_channel(true);
    boot_info_t boot;confirmed=rom_get_boot_info(&boot) && !(boot.tbyb_and_update_info&BOOT_TBYB_AND_UPDATE_FLAG_BUY_PENDING);
    if(confirmed) watchdog_enable(1000,true);
    last_command=time_us_64();
    static uint8_t request[EVO_FRAME_SIZE],response[EVO_FRAME_SIZE],discard[EVO_FRAME_SIZE],zeros[EVO_FRAME_SIZE];
    while(true) {
        if(!transfer(zeros,request,false)) continue;
        memset(response,0,sizeof(response));evo_put32(response,EVO_FRAME_MAGIC);response[4]=EVO_PROTOCOL_VERSION;response[5]=request[5];evo_put16(response+6,evo_get16(request+6));evo_put16(response+12,EVO_PAYLOAD_SIZE);
        unsigned status=command(request,response+16);evo_put16(response+14,status);
        if(status==EVO_OK) last_command=time_us_64();
        evo_put32(response+284,evo_crc(response,284));
        bool sent=transfer(response,discard,true);
        if(reboot_pending) { stop_motors();if(sent) sleep_ms(20);rom_reboot(REBOOT2_FLAG_REBOOT_TYPE_FLASH_UPDATE,50,XIP_BASE+target_offset,0);while(true) tight_loop_contents(); }
    }
}
