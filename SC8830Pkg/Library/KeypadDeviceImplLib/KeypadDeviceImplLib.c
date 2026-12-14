/**
  Key source for the Galaxy Tab E 7.0 (goyavewifi / SM-T113NU, SC8830 "Shark").

  Keys (from the downstream DTS node "keypad@f5208000", a 2 row x 3 column
  matrix, plus the "gpio_keys" node):

      key           row col   Linux code   UEFI mapping
      volume down    1   0    114 (0x72)   SCAN_DOWN
      volume up      0   0    115 (0x73)   SCAN_UP
      volume up (2)  0   2    115 (0x73)   SCAN_UP
      home           0   1    102 (0x66)   Enter  (acts as the "power/select" key)
      home (gpio)    GPIO 113, active low    Enter

  The previous implementation treated the Linux key codes (114/115) as GPIO
  bit numbers of the keypad controller ("1 << 114" is undefined), read an
  arbitrary register at KPD+4, never initialised the Volume Up context and
  used the kernel's virtual address (0xF5208000) instead of the physical
  address 0x40250000.
**/

#include <PiDxe.h>

#include <Library/KeypadDeviceImplLib.h>
#include <Library/KeypadDeviceHelperLib.h>
#include <Library/SprdGpioLib.h>
#include <Protocol/KeypadDevice.h>
#include <Library/IoLib.h>
#include <Library/DebugLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/GraphicsOutput.h>

#include <Protocol/SimpleTextIn.h>

//
// SC8830 keypad controller (physical address).  Register offsets follow the
// Spreadtrum "sci-keypad" driver.
//
#define SPRD_KPD_BASE              0x40250000UL
#define KPD_KEY_STATUS             0x002C

//
// KPD_KEY_STATUS holds up to four simultaneously pressed keys, one byte each:
//   bit 7    : slot valid
//   bits 6:4 : column
//   bits 3:0 : row
// A slot that does not decode to a (row, col) listed in the key table is
// ignored, so a wrong assumption here can never produce phantom key presses.
//
#define KPD_SLOT_COUNT             4
#define KPD_SLOT_VALID             0x80

#define HOME_GPIO                  113     // gpio_keys: gpio 0x71, active low
#define NO_GPIO                    0xFFFF

typedef struct {
  UINT8   Row;
  UINT8   Col;
} MATRIX_POS;

typedef struct {
  KEY_CONTEXT  Context;
  UINT16       ScanCode;
  CHAR16       UnicodeChar;
  UINT8        NumPos;
  MATRIX_POS   Pos[2];
  UINT16       Gpio;                       // NO_GPIO if the key has none
} KEY_DEF;

STATIC KEY_DEF  mKeys[] = {
  // Volume Down
  {
    .ScanCode    = SCAN_DOWN,
    .UnicodeChar = 0,
    .NumPos      = 1,
    .Pos         = { { 1, 0 } },
    .Gpio        = NO_GPIO,
  },
  // Volume Up (two matrix positions in the DTS)
  {
    .ScanCode    = SCAN_UP,
    .UnicodeChar = 0,
    .NumPos      = 2,
    .Pos         = { { 0, 0 }, { 0, 2 } },
    .Gpio        = NO_GPIO,
  },
  // Home -> Enter
  {
    .ScanCode    = SCAN_NULL,
    .UnicodeChar = CHAR_CARRIAGE_RETURN,
    .NumPos      = 1,
    .Pos         = { { 0, 1 } },
    .Gpio        = HOME_GPIO,
  },
};

STATIC
VOID
KeyDefInit (
  IN OUT KEY_DEF  *Key
  )
{
  LibKeyInitializeKeyContext (&Key->Context);
  Key->Context.KeyData.Key.ScanCode    = Key->ScanCode;
  Key->Context.KeyData.Key.UnicodeChar = Key->UnicodeChar;
}

RETURN_STATUS
EFIAPI
KeypadDeviceImplConstructor (
  VOID
  )
{
  UINTN  Index;

  for (Index = 0; Index < ARRAY_SIZE (mKeys); Index++) {
    KeyDefInit (&mKeys[Index]);

    if (mKeys[Index].Gpio != NO_GPIO) {
      SprdGpioSetDirection (mKeys[Index].Gpio, FALSE);   // input
    }
  }

  return RETURN_SUCCESS;
}

EFI_STATUS
EFIAPI
KeypadDeviceImplReset (
  IN KEYPAD_DEVICE_PROTOCOL  *This
  )
{
  UINTN  Index;

  for (Index = 0; Index < ARRAY_SIZE (mKeys); Index++) {
    KeyDefInit (&mKeys[Index]);
  }

  return EFI_SUCCESS;
}

/**
  Debug aid that does not depend on the text console: draws the 32 bits of a
  register as squares at the top-right of the screen on a black strip
  (white = 1, dark red = 0, bit 31 on the left, a wider gap between nibbles).
  Row 0 = KEY_STATUS (0x2C), row 1 = INT_RAW (0x08), row 2/3 = the same two
  registers XOR their idle baseline (green = bit differs from idle).
  Only redrawn on change.
**/
STATIC
VOID
ShowBits (
  IN UINTN   Row,
  IN UINT32  Value
  )
{
  STATIC EFI_GRAPHICS_OUTPUT_PROTOCOL  *Gop = NULL;
  STATIC UINT32                        Shown[4] = { 0xA5A5A5A5, 0xA5A5A5A5, 0xA5A5A5A5, 0xA5A5A5A5 };
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL        Pix;
  UINTN                                Bit;
  UINTN                                X0;
  UINTN                                X;
  UINTN                                Y;

  #define CELL   24
  #define GAP    4
  #define NGAP   8
  #define TOTAL  (32 * (CELL + GAP) + 7 * NGAP)

  if (Row > 3) {
    return;
  }

  if (Gop == NULL) {
    if (gBS == NULL ||
        EFI_ERROR (gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&Gop))) {
      Gop = NULL;
      return;
    }
  }

  if (Gop->Mode == NULL || Gop->Mode->Info == NULL ||
      Gop->Mode->Info->HorizontalResolution < TOTAL + 8) {
    return;
  }

  if (Shown[Row] == Value) {
    return;
  }

  Shown[Row] = Value;

  X0 = Gop->Mode->Info->HorizontalResolution - TOTAL - 4;
  Y  = 4 + Row * (CELL + 8);

  // black backing strip so console text cannot be confused with the squares
  Pix.Red = 0; Pix.Green = 0; Pix.Blue = 0; Pix.Reserved = 0;
  Gop->Blt (Gop, &Pix, EfiBltVideoFill, 0, 0, X0 - 2, Y - 2, TOTAL + 4, CELL + 4, 0);

  X = X0;
  for (Bit = 0; Bit < 32; Bit++) {
    if (Row >= 2) {
      // rows 2/3: bits that differ from the idle baseline -> green
      if ((Value >> (31 - Bit)) & 1) {
        Pix.Red = 0;  Pix.Green = 255; Pix.Blue = 0;
      } else {
        Pix.Red = 40; Pix.Green = 40;  Pix.Blue = 40;
      }
    } else if ((Value >> (31 - Bit)) & 1) {
      Pix.Red = 255; Pix.Green = 255; Pix.Blue = 255;
    } else {
      Pix.Red = 100; Pix.Green = 0;   Pix.Blue = 0;
    }

    Gop->Blt (Gop, &Pix, EfiBltVideoFill, 0, 0, X, Y, CELL, CELL, 0);
    X += CELL + GAP;
    if ((Bit & 3) == 3) {
      X += NGAP;
    }
  }
}

/**
  Returns a bitmap of the matrix positions currently pressed.
  Bit (Row * 4 + Col) is set for a pressed (Row, Col).
**/
STATIC
UINT32
ReadMatrix (
  VOID
  )
{
  UINT32  Status;
  UINT32  Pressed;
  UINTN   Slot;
  UINT32  V;

  Status = MmioRead32 (SPRD_KPD_BASE + KPD_KEY_STATUS);

  //
  // All ones means the block is not clocked / the bus returned garbage.
  //
  if (Status == 0xFFFFFFFF) {
    return 0;
  }

  Pressed = 0;
  for (Slot = 0; Slot < KPD_SLOT_COUNT; Slot++) {
    V = (Status >> (8 * Slot)) & 0xFF;
    if ((V & KPD_SLOT_VALID) != 0) {
      UINT32  Row = V & 0xF;
      UINT32  Col = (V >> 4) & 0x7;

      if (Row < 2 && Col < 4) {
        Pressed |= 1U << (Row * 4 + Col);
      }
    }
  }

  {
    STATIC UINT32  Poll = 0;
    STATIC UINT32  Base0 = 0;
    STATIC UINT32  Base1 = 0;
    UINT32         Raw;

    Raw = MmioRead32 (SPRD_KPD_BASE + 0x8);

    // Capture the "idle" baseline once, ~500 polls after start (no key held then)
    if (Poll < 600) {
      Poll++;
      if (Poll == 500) {
        Base0 = Status;
        Base1 = Raw;
      }
    }

    ShowBits (0, Status);
    ShowBits (1, Raw);
    if (Poll >= 500) {
      ShowBits (2, Status ^ Base0);
      ShowBits (3, Raw ^ Base1);
    }
  }

  return Pressed;
}

EFI_STATUS
KeypadDeviceImplGetKeys (
  IN KEYPAD_DEVICE_PROTOCOL  *This,
  IN KEYPAD_RETURN_API       *KeypadReturnApi,
  IN UINT64                  Delta
  )
{
  UINT32   Matrix;
  UINTN    Index;
  UINTN    P;
  BOOLEAN  IsPressed;

  Matrix = ReadMatrix ();

  for (Index = 0; Index < ARRAY_SIZE (mKeys); Index++) {
    KEY_DEF  *Key = &mKeys[Index];

    IsPressed = FALSE;

    for (P = 0; P < Key->NumPos; P++) {
      if ((Matrix & (1U << (Key->Pos[P].Row * 4 + Key->Pos[P].Col))) != 0) {
        IsPressed = TRUE;
      }
    }

    if (!IsPressed && (Key->Gpio != NO_GPIO)) {
      // gpio_keys entry is active low
      IsPressed = !SprdGpioRead (Key->Gpio);
    }

    LibKeyUpdateKeyStatus (&Key->Context, KeypadReturnApi, IsPressed, Delta);
  }

  return EFI_SUCCESS;
}
