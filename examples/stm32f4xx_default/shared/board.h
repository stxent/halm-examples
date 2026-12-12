/*
 * stm32f4xx_default/shared/board.h
 * Copyright (C) 2024 xent
 * Project is distributed under the terms of the GNU General Public License v3.0
 */

#ifndef STM32F4XX_DEFAULT_SHARED_BOARD_H_
#define STM32F4XX_DEFAULT_SHARED_BOARD_H_
/*----------------------------------------------------------------------------*/
#include <halm/platform/stm32/dma_base.h>
#include <halm/generic/work_queue_irq.h>
#include <halm/pin.h>
/*----------------------------------------------------------------------------*/
#define BOARD_TYPE_BLACKBOARD
/* #define BOARD_TYPE_BLACKPILL */

#ifdef BOARD_TYPE_BLACKBOARD
#  define BOARD_LED_0       PIN(PORT_F, 9)
#  define BOARD_LED_1       PIN(PORT_F, 10)
#  define BOARD_SPI_CS_0    PIN(PORT_B, 14)

#  define BOARD_I2C2_SCL    PIN(PORT_B, 10)
#  define BOARD_I2C2_SDA    PIN(PORT_B, 11)

#  define BOARD_SPI1_MISO   PIN(PORT_B, 4)
#  define BOARD_SPI1_MOSI   PIN(PORT_B, 5)
#  define BOARD_SPI1_SCK    PIN(PORT_B, 3)
#else
#  define BOARD_LED_0       PIN(PORT_C, 13)
#  define BOARD_LED_1       PIN(PORT_B, 2)
#  define BOARD_LED_2       PIN(PORT_A, 15)
#  define BOARD_SPI_CS_0    PIN(PORT_A, 4)

#  define BOARD_I2C2_SCL    PIN(PORT_B, 10)
#  define BOARD_I2C2_SDA    PIN(PORT_B, 3)

#  define BOARD_SPI1_MISO   PIN(PORT_B, 4)
#  define BOARD_SPI1_MOSI   PIN(PORT_A, 7)
#  define BOARD_SPI1_SCK    PIN(PORT_A, 5)
#endif

#define BOARD_BUTTON      PIN(PORT_A, 0)
#define BOARD_BUTTON_INV  false
#define BOARD_LED         BOARD_LED_0
#define BOARD_LED_INV     true
#define BOARD_PWM_0       PIN(PORT_A, 6)
#define BOARD_PWM_1       PIN(PORT_B, 5)
#define BOARD_PWM         BOARD_PWM_0
#define BOARD_SPI_CS_1    PIN(PORT_B, 12)
#define BOARD_UART_BUFFER 128

#define BOARD_MEM_CS      BOARD_SPI_CS_0
#define BOARD_SDIO_CS     BOARD_SPI_CS_1
#define BOARD_SPI_CS      BOARD_SPI_CS_1

#define BOARD_USB_CDC_INT 0x81
#define BOARD_USB_CDC_RX  0x02
#define BOARD_USB_CDC_TX  0x82
#define BOARD_USB_MSC_RX  0x01
#define BOARD_USB_MSC_TX  0x81
#define BOARD_USB_UAC_FB  0x02
#define BOARD_USB_UAC_RX  0x01
#define BOARD_USB_UAC_TX  0x81

#define BOARD_MEMCOPY_CH  DMA1_STREAM0

DEFINE_WQ_IRQ(WQ_LP)
/*----------------------------------------------------------------------------*/
struct Interface;
struct Interrupt;
struct Pwm;
struct Timer;
struct Usb;
struct Watchdog;

struct PwmPackage
{
  struct Timer *timer;
  struct Timer *timers[3];
  struct Pwm *output;
  struct Pwm *outputs[3];
};

struct StreamPackage
{
  struct Interface *interface;
  struct Stream *rx;
  struct Stream *tx;
};
/*----------------------------------------------------------------------------*/
size_t boardGetAdcPinCount(void);
void boardSetAdcTimerRate(struct Timer *, size_t, unsigned int);
void boardSetupClockExt(void);
void boardSetupClockPll(void);
void boardSetupLowPriorityWQ(void);
struct Interface *boardSetupAdc(void);
struct Interface *boardSetupAdcDma(void);
struct Timer *boardSetupAdcTimer(void);
struct Interrupt *boardSetupButton(void);
struct Interface *boardSetupCan(struct Timer *);
struct Interface *boardSetupFlash(void);
struct Timer *boardSetupFreerunningTimer(void);
struct Interface *boardSetupI2C(void);
struct Interface *boardSetupI2C1(void);
struct Interface *boardSetupI2C2(void);
struct StreamPackage boardSetupI2S(void);
void *boardSetupMemorySRAM(void);
struct PwmPackage boardSetupPwm(bool);
struct Interface *boardSetupSdio(bool, struct Timer *);
struct Interface *boardSetupSerial(void);
struct Interface *boardSetupSerialDma(void);
struct Interface *boardSetupSpi(void);
struct Interface *boardSetupSpi1(void);
struct Interface *boardSetupSpi2(void);
struct Interface *boardSetupSpiSdio(void);
struct Interface *boardSetupSwo(void);
struct Timer *boardSetupTimer(void);
struct Timer *boardSetupTimerAux(void);
struct Timer *boardSetupTimer2(void);
struct Timer *boardSetupTimer5(void);
struct Usb *boardSetupUsb(void);
struct Watchdog *boardSetupWdt(bool);
/*----------------------------------------------------------------------------*/
#endif /* STM32F4XX_DEFAULT_SHARED_BOARD_H_ */
