/*
 * SPRD (Spreadtrum SC8830 "Shark") digital-die GPIO controller driver.
 *
 * Register layout (from the Linux sprd d-gpio driver, 16 pins per bank):
 *   bank base = GPIO_BASE + (gpio >> 4) * 0x80
 *   +0x00 DATA  +0x04 DMSK  +0x08 DIR  +0x28 INEN
 * DATA can only be read/written for pins whose DMSK bit is 1.
 *
 * Previous version read/wrote GPIO_BASE directly with the pin number used as
 * a *bit shift* (undefined for pins >= 32) and used a virtual address.
 */

#include <Uefi.h>

#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/PcdLib.h>
#include <Library/UefiBootServicesTableLib.h>

#include <Protocol/SprdGpio.h>

#define GPIO_GROUP_OFFSET  0x80

#define REG_GPIO_DATA      0x0000
#define REG_GPIO_DMSK      0x0004
#define REG_GPIO_DIR       0x0008
#define REG_GPIO_INEN      0x0028

STATIC
UINTN
GpioBank (
  IN UINT32  Gpio
  )
{
  return (UINTN)FixedPcdGet32 (GpioBase) + (UINTN)(Gpio >> 4) * GPIO_GROUP_OFFSET;
}

STATIC
VOID
GpioUpdate (
  IN UINTN   Reg,
  IN UINT32  Mask,
  IN BOOLEAN Set
  )
{
  UINT32  V;

  V = MmioRead32 (Reg);
  if (Set) {
    V |= Mask;
  } else {
    V &= ~Mask;
  }

  MmioWrite32 (Reg, V);
}

UINT32
EFIAPI
GpioGet (
  IN UINT32  GpioNumber
  )
{
  UINTN   Bank;
  UINT32  Mask;

  if (GpioNumber >= SPRD_D_GPIO_COUNT) {
    return 0xFFFFFFFF;
  }

  Bank = GpioBank (GpioNumber);
  Mask = 1U << (GpioNumber & 0xF);

  // DATA only reflects pins whose DMSK bit is set.
  GpioUpdate (Bank + REG_GPIO_DMSK, Mask, TRUE);

  return (MmioRead32 (Bank + REG_GPIO_DATA) & Mask) ? 1 : 0;
}

UINT32
EFIAPI
GpioSetDirection (
  IN UINT32  GpioNumber,
  IN UINT32  Direction
  )
{
  UINTN   Bank;
  UINT32  Mask;

  if (GpioNumber >= SPRD_D_GPIO_COUNT) {
    return 1;
  }

  Bank = GpioBank (GpioNumber);
  Mask = 1U << (GpioNumber & 0xF);

  GpioUpdate (Bank + REG_GPIO_DMSK, Mask, TRUE);

  if (Direction == GPIO_OUTPUT) {
    GpioUpdate (Bank + REG_GPIO_INEN, Mask, FALSE);
    GpioUpdate (Bank + REG_GPIO_DIR,  Mask, TRUE);
  } else {
    GpioUpdate (Bank + REG_GPIO_DIR,  Mask, FALSE);
    GpioUpdate (Bank + REG_GPIO_INEN, Mask, TRUE);
  }

  return 0;
}

UINT32
EFIAPI
GpioSet (
  IN UINT32  GpioNumber,
  IN UINT32  Value
  )
{
  UINTN   Bank;
  UINT32  Mask;

  if (GpioNumber >= SPRD_D_GPIO_COUNT) {
    return 1;
  }

  Bank = GpioBank (GpioNumber);
  Mask = 1U << (GpioNumber & 0xF);

  GpioUpdate (Bank + REG_GPIO_DMSK, Mask, TRUE);
  GpioUpdate (Bank + REG_GPIO_DATA, Mask, Value != 0);
  GpioUpdate (Bank + REG_GPIO_DIR,  Mask, TRUE);

  return 0;
}

SPRD_GPIO  gSprdGpio = {
  GpioGet,
  GpioSet,
  GpioSetDirection
};

EFI_STATUS
EFIAPI
SprdGpioDxeInitialize (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;
  EFI_HANDLE  Handle = NULL;

  DEBUG ((DEBUG_INFO, "SprdGpioDxe: Initializing Spreadtrum GPIO Driver\n"));

  Status = gBS->InstallMultipleProtocolInterfaces (
                  &Handle,
                  &gSprdGpioProtocolGuid,
                  &gSprdGpio,
                  NULL
                  );
  ASSERT_EFI_ERROR (Status);

  return Status;
}
