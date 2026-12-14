#include <Uefi.h>
#include <Library/IoLib.h>
#include <Library/DebugLib.h>
#include <Library/PcdLib.h>
#include <Library/SprdGpioLib.h>

// SC8830 digital-die GPIO: 16 pins per 0x80 byte bank, see SprdGpioDxe.c
#define GPIO_GROUP_OFFSET  0x80
#define REG_GPIO_DATA      0x0000
#define REG_GPIO_DMSK      0x0004
#define REG_GPIO_DIR       0x0008
#define REG_GPIO_INEN      0x0028

STATIC
UINTN
BankOf (
  IN UINTN  GpioNum
  )
{
  return (UINTN)FixedPcdGet32 (GpioBase) + (GpioNum >> 4) * GPIO_GROUP_OFFSET;
}

STATIC
VOID
Upd (
  IN UINTN    Reg,
  IN UINT32   Mask,
  IN BOOLEAN  Set
  )
{
  UINT32  V = MmioRead32 (Reg);

  MmioWrite32 (Reg, Set ? (V | Mask) : (V & ~Mask));
}

VOID
SprdGpioSetDirection (
  IN UINTN    GpioNum,
  IN BOOLEAN  Output
  )
{
  UINTN   B = BankOf (GpioNum);
  UINT32  M = 1U << (GpioNum & 0xF);

  Upd (B + REG_GPIO_DMSK, M, TRUE);
  if (Output) {
    Upd (B + REG_GPIO_INEN, M, FALSE);
    Upd (B + REG_GPIO_DIR,  M, TRUE);
  } else {
    Upd (B + REG_GPIO_DIR,  M, FALSE);
    Upd (B + REG_GPIO_INEN, M, TRUE);
  }
}

VOID
SprdGpioWrite (
  IN UINTN    GpioNum,
  IN BOOLEAN  Value
  )
{
  UINTN   B = BankOf (GpioNum);
  UINT32  M = 1U << (GpioNum & 0xF);

  Upd (B + REG_GPIO_DMSK, M, TRUE);
  Upd (B + REG_GPIO_DATA, M, Value);
}

BOOLEAN
SprdGpioRead (
  IN UINTN  GpioNum
  )
{
  UINTN   B = BankOf (GpioNum);
  UINT32  M = 1U << (GpioNum & 0xF);

  Upd (B + REG_GPIO_DMSK, M, TRUE);
  return (MmioRead32 (B + REG_GPIO_DATA) & M) != 0;
}
