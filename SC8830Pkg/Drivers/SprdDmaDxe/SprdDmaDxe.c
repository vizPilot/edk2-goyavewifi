
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/TimerLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/DmaLib.h>

#include <Protocol/HardwareInterrupt.h>

#define SPRD_DMA_BASE    0x20100000
#define SPRD_DMA_SIZE	 0x4000

#define SPRD_DMA_MAX     10

#define MISC_DYNAMIC_MINOR	255

#define DMA_COPY_MINOR MISC_DYNAMIC_MINOR
#define DMA_COPY_USER_MAX 4

EFI_STATUS
EFIAPI
SprdDmaDxeInitialize (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE *SystemTable)
{
	DEBUG((EFI_D_INFO, "SprdDmaDxe: Initializing Spreadtrum DMA Driver\n"));
	return EFI_SUCCESS;
}