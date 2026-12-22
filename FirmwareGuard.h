#if !defined FIRMWAREGUARD_H
#define FIRMWAREGUARD_H

/* Protection against a bad software update. A new firmware is on trial until confirm() is called.
 * If it restarts before that, or the time is over, the lamp goes back to the previous firmware */
namespace FirmwareGuard
{
  /* Start the trial, if this is a new firmware. Call it as early as possible */
  void begin();
  /* This firmware works: keep it */
  void confirm();
  bool on_trial();
  /* The last installed firmware did not work, and this is the previous one */
  bool rolled_back();
}

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
