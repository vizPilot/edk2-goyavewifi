#ifndef __PROTOCOL_SPRD_GPIO_H__
#define __PROTOCOL_SPRD_GPIO_H__

#define SPRD_GPIO_GUID                                                         \
  {                                                                            \
    0xfac1b8a5, 0x8ce6, 0x4cbc,                                                \
    {                                                                          \
      0xad, 0x09, 0xa3, 0xb8, 0x2a, 0x82, 0x45, 0xe9                           \
    }                                                                          \
  }

#define GPIO_PULL_NONE   0
#define GPIO_PULL_DOWN   1
#define GPIO_PULL_UP     3

#define GPIO_DRV_FAST    0
#define GPIO_DRV_SLOW    1

#define GPIO_INPUT       0
#define GPIO_OUTPUT      1

#define GPIO_INVALID_ID  0xffff

//
// Digital-die GPIO controller: GPIO 0..255 (16 pins per 0x80 byte bank).
//
#define SPRD_D_GPIO_COUNT  256

typedef struct _SPRD_GPIO SPRD_GPIO;

/// Returns the logic level (0/1) of the pin, or 0xFFFFFFFF for an invalid pin.
typedef UINT32 (*GPIO_GET)(UINT32 GpioNumber);

/// Drives the pin (and makes it an output).  Returns 0 on success.
typedef UINT32 (*GPIO_SET)(UINT32 GpioNumber, UINT32 Value);

/// Configures the pin as input (GPIO_INPUT) or output (GPIO_OUTPUT).
typedef UINT32 (*GPIO_SET_DIRECTION)(UINT32 GpioNumber, UINT32 Direction);

struct _SPRD_GPIO {
  GPIO_GET             Get;
  GPIO_SET             Set;
  GPIO_SET_DIRECTION   SetDirection;
};

extern EFI_GUID  gSprdGpioProtocolGuid;

#endif
