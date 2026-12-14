/** @file
  TimerLib for the Spreadtrum SC8830 (Shark) SoC.

  The original generic ARM implementation busy-waits on the Cortex-A7
  architectural counter.  On this SoC the counter is not guaranteed to be
  running when the Samsung bootloader hands over control, and when it is not,
  every MicroSecondDelay() call hangs forever (this is what froze the eMMC
  and SDHCI code, which delay all the time).

  This version:
    1. Uses the ARM architectural counter only if it is proven to tick.
    2. Otherwise falls back to a busy loop that is calibrated against the
       SPRD system counter (SYSCNT @ 0x40230000, 1 kHz, SYS_CNT0 = +0x04).
    3. If even SYSCNT is not ticking, uses a conservative fixed loop count
       (always errs on the "wait too long" side, never too short).

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Base.h>
#include <Library/ArmLib.h>
#include <Library/BaseLib.h>
#include <Library/TimerLib.h>
#include <Library/DebugLib.h>
#include <Library/PcdLib.h>
#include <Library/IoLib.h>
#include <Library/ArmGenericTimerCounterLib.h>

#define SPRD_SYSCNT_CNT0         0x40230004UL   // 1 kHz free running counter
#define SYSCNT_FREQ_HZ           1000U

// Worst case CPU clock of the Shark Cortex-A7 is ~1.5 GHz and one iteration
// of the spin loop takes at least one cycle: 1500 iterations >= 1 us.
#define FALLBACK_LOOPS_PER_US    1500U

STATIC BOOLEAN  mInitialized   = FALSE;
STATIC BOOLEAN  mUseArchTimer  = FALSE;
STATIC UINT32   mLoopsPerUs    = FALLBACK_LOOPS_PER_US;
STATIC BOOLEAN  mSysCntAlive   = FALSE;

STATIC
VOID
SpinLoops (
  IN UINT32  Count
  )
{
  while (Count-- != 0) {
    __asm__ __volatile__ ("" ::: "memory");
  }
}

STATIC
UINT32
ReadSysCnt (
  VOID
  )
{
  UINT32  A;
  UINT32  B;

  //
  // The counter is clocked by a slow clock and is read asynchronously from
  // the AP clock domain, so make sure that two consecutive reads agree.
  //
  do {
    A = MmioRead32 (SPRD_SYSCNT_CNT0);
    B = MmioRead32 (SPRD_SYSCNT_CNT0);
  } while (A != B);

  return B;
}

STATIC
VOID
CalibrateAgainstSysCnt (
  VOID
  )
{
  UINT32  Try;
  UINT32  Start;
  UINT32  Loops;
  UINT32  Best;
  UINT32  Guard;

  Best = 0;

  for (Try = 0; Try < 3; Try++) {
    //
    // Align on a SYSCNT edge.
    //
    Start = ReadSysCnt ();
    Guard = 0;
    while (ReadSysCnt () == Start) {
      SpinLoops (1000);
      if (++Guard > 2000000) {
        return;                      // SYSCNT is not ticking
      }
    }

    //
    // Count how many loop iterations fit in exactly one tick (1 ms).
    //
    Start = ReadSysCnt ();
    Loops = 0;
    while (ReadSysCnt () == Start) {
      SpinLoops (1000);
      Loops += 1000;
      if (Loops > 0x40000000U) {
        return;
      }
    }

    //
    // An interrupt or cache miss can only make us count fewer iterations,
    // so the maximum is the least perturbed measurement.
    //
    if (Loops > Best) {
      Best = Loops;
    }
  }

  mSysCntAlive = TRUE;
  mLoopsPerUs  = Best / 1000U;
  if (mLoopsPerUs == 0) {
    mLoopsPerUs = 1;
  }
}

STATIC
VOID
TimerInit (
  VOID
  )
{
  UINT64  C0;
  UINT64  C1;

  if (mInitialized) {
    return;
  }

  mInitialized = TRUE;

  if (ArmIsArchTimerImplemented ()) {
    //
    // Only touch CNTFRQ when the bootloader left it at zero.
    //
    if ((ArmGenericTimerGetTimerFreq () == 0) &&
        (PcdGet32 (PcdArmArchTimerFreqInHz) != 0) &&
        ArmHasSecurityExtensions ())
    {
      ArmGenericTimerSetTimerFreq (PcdGet32 (PcdArmArchTimerFreqInHz));
    }

    //
    // Prove that the counter really ticks.
    //
    C0 = ArmGenericTimerGetSystemCount ();
    SpinLoops (20000);
    C1 = ArmGenericTimerGetSystemCount ();

    if ((C1 != C0) &&
        ((ArmGenericTimerGetTimerFreq () != 0) ||
         (PcdGet32 (PcdArmArchTimerFreqInHz) != 0)))
    {
      mUseArchTimer = TRUE;
      return;
    }
  }

  CalibrateAgainstSysCnt ();
}

STATIC
UINT32
GetPlatformTimerFreq (
  VOID
  )
{
  UINT32  Freq;

  if (!mUseArchTimer) {
    return SYSCNT_FREQ_HZ;
  }

  Freq = PcdGet32 (PcdArmArchTimerFreqInHz);
  if (Freq == 0) {
    Freq = (UINT32)ArmGenericTimerGetTimerFreq ();
  }

  return Freq;
}

RETURN_STATUS
EFIAPI
TimerConstructor (
  VOID
  )
{
  TimerInit ();
  return RETURN_SUCCESS;
}

/**
  Stalls the CPU for the number of microseconds specified by MicroSeconds.
**/
UINTN
EFIAPI
MicroSecondDelay (
  IN      UINTN  MicroSeconds
  )
{
  UINT64  Ticks;
  UINT64  Now;
  UINT64  Loops;

  TimerInit ();

  if (mUseArchTimer) {
    Ticks = DivU64x32 (
              MultU64x32 ((UINT64)MicroSeconds, GetPlatformTimerFreq ()),
              1000000U
              );
    Now    = ArmGenericTimerGetSystemCount ();
    Ticks += Now;
    while (Now < Ticks) {
      Now = ArmGenericTimerGetSystemCount ();
    }

    return MicroSeconds;
  }

  Loops = MultU64x32 ((UINT64)MicroSeconds, mLoopsPerUs);
  while (Loops > 0) {
    UINT32  Chunk = (Loops > 0x10000000ULL) ? 0x10000000U : (UINT32)Loops;
    SpinLoops (Chunk);
    Loops -= Chunk;
  }

  return MicroSeconds;
}

/**
  Stalls the CPU for at least the given number of nanoseconds.
**/
UINTN
EFIAPI
NanoSecondDelay (
  IN      UINTN  NanoSeconds
  )
{
  UINTN  MicroSeconds;

  MicroSeconds  = NanoSeconds / 1000;
  MicroSeconds += ((NanoSeconds % 1000) == 0) ? 0 : 1;

  MicroSecondDelay (MicroSeconds);

  return NanoSeconds;
}

/**
  Retrieves the current value of a 64-bit free running performance counter.
**/
UINT64
EFIAPI
GetPerformanceCounter (
  VOID
  )
{
  TimerInit ();

  if (mUseArchTimer) {
    return ArmGenericTimerGetSystemCount ();
  }

  if (mSysCntAlive) {
    return ReadSysCnt ();
  }

  //
  // No usable hardware counter: return a monotonic software counter so that
  // callers computing deltas never see time going backwards.
  //
  STATIC UINT64  SoftCounter = 0;
  return ++SoftCounter;
}

UINT64
EFIAPI
GetPerformanceCounterProperties (
  OUT      UINT64  *StartValue   OPTIONAL,
  OUT      UINT64  *EndValue     OPTIONAL
  )
{
  TimerInit ();

  if (StartValue != NULL) {
    *StartValue = 0ULL;
  }

  if (EndValue != NULL) {
    *EndValue = mUseArchTimer ? 0xFFFFFFFFFFFFFFFFULL : 0xFFFFFFFFULL;
  }

  return (UINT64)GetPlatformTimerFreq ();
}

UINT64
EFIAPI
GetTimeInNanoSecond (
  IN      UINT64  Ticks
  )
{
  UINT64  NanoSeconds;
  UINT32  Remainder;
  UINT32  TimerFreq;

  TimerInit ();
  TimerFreq = GetPlatformTimerFreq ();

  NanoSeconds = MultU64x32 (
                  DivU64x32Remainder (Ticks, TimerFreq, &Remainder),
                  1000000000U
                  );

  NanoSeconds += DivU64x32 (
                   MultU64x32 ((UINT64)Remainder, 1000000000U),
                   TimerFreq
                   );

  return NanoSeconds;
}
