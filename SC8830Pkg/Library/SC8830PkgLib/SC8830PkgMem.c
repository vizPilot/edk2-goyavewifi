/** @file
*
*  Copyright (c) 2011, ARM Limited. All rights reserved.
*  Copyright (c) 2019, RUIKAI LIU and MR TUNNEL. All rights reserved.
*
*  This program and the accompanying materials
*  are licensed and made available under the terms and conditions of the BSD License
*  which accompanies this distribution.  The full text of the license may be found at
*  http://opensource.org/licenses/bsd-license.php
*
*  THE PROGRAM IS DISTRIBUTED UNDER THE BSD LICENSE ON AN "AS IS" BASIS,
*  WITHOUT WARRANTIES OR REPRESENTATIONS OF ANY KIND, EITHER EXPRESS OR IMPLIED.
*
**/

#include <Library/ArmPlatformLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Configuration/DeviceMemoryMap.h>
/**
  Return the Virtual Memory Map of your platform
  This Virtual Memory Map is used by MemoryInitPei Module to initialize the MMU on your platform.
  @param[out]   VirtualMemoryMap    Array of ARM_MEMORY_REGION_DESCRIPTOR describing a Physical-to-
                                    Virtual Memory mapping. This array must be ended by a zero-filled
                                    entry
**/

STATIC
VOID
AddHob
(
    PARM_MEMORY_REGION_DESCRIPTOR_EX Desc
)
{
	BuildResourceDescriptorHob(
		Desc->ResourceType,
		Desc->ResourceAttribute,
		Desc->Address,
		Desc->Length
	);

	BuildMemoryAllocationHob(
		Desc->Address,
		Desc->Length,
		Desc->MemoryType
	);
}

VOID
ArmPlatformGetVirtualMemoryMap (
  IN ARM_MEMORY_REGION_DESCRIPTOR** VirtualMemoryMap
  )
{
  //
  // Must be static: the caller keeps using the pointer after this function
  // returns (it used to point at a stack array).
  //
  STATIC ARM_MEMORY_REGION_DESCRIPTOR  MemoryDescriptor[MAX_ARM_MEMORY_REGION_DESCRIPTOR_COUNT];
  PARM_MEMORY_REGION_DESCRIPTOR_EX     MemoryDescriptorEx = gDeviceMemoryDescriptorEx;
  UINTN                                Index = 0;

  //
  // The table is terminated by an entry with Length == 0 (it used to be
  // compared against Address == 0xFFFFFFFF, which never happens, so the loop
  // ran off the end of the table).
  //
  while (MemoryDescriptorEx->Length != 0) {
    ASSERT (Index < (MAX_ARM_MEMORY_REGION_DESCRIPTOR_COUNT - 1));

    if ((MemoryDescriptorEx->HobOption == AddMem) ||
        (MemoryDescriptorEx->HobOption == AddDev))
    {
      AddHob (MemoryDescriptorEx);
    }

    MemoryDescriptor[Index].PhysicalBase = MemoryDescriptorEx->Address;
    MemoryDescriptor[Index].VirtualBase  = MemoryDescriptorEx->Address;
    MemoryDescriptor[Index].Length       = MemoryDescriptorEx->Length;
    MemoryDescriptor[Index].Attributes   = MemoryDescriptorEx->ArmAttributes;

    Index++;
    MemoryDescriptorEx++;
  }

  // Terminator
  MemoryDescriptor[Index].PhysicalBase = 0;
  MemoryDescriptor[Index].VirtualBase  = 0;
  MemoryDescriptor[Index].Length       = 0;
  MemoryDescriptor[Index].Attributes   = 0;

  *VirtualMemoryMap = MemoryDescriptor;
}
