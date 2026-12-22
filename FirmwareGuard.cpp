#include "FirmwareGuard.h"
#include "config.h"
#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>

static bool m_on_trial = false;
static esp_timer_handle_t m_timer = NULL;

/* The Arduino core would accept every new firmware before setup(). Tell it that we do it later */
extern "C" bool verifyRollbackLater() { return true; }

/* Runs in its own task, so it also works if the main loop is blocked.
 * After a restart during the trial, the bootloader starts the previous firmware */
static void trial_failed(void*)
{
  esp_restart();
}

void FirmwareGuard::begin()
{
  esp_ota_img_states_t state;
  if(esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK) return;
  if(state != ESP_OTA_IMG_PENDING_VERIFY) return;

  m_on_trial = true;
  Serial.println("New firmware on trial");

  esp_timer_create_args_t arguments = {};
  arguments.callback = trial_failed;
  arguments.name = "firmware_trial";
  if(esp_timer_create(&arguments, &m_timer) == ESP_OK) esp_timer_start_once(m_timer, FIRMWARE_CONFIRM_TIMEOUT * 1000ULL);
}

void FirmwareGuard::confirm()
{
  if(!m_on_trial) return;
  if(esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return;
  if(m_timer != NULL) esp_timer_stop(m_timer);
  m_on_trial = false;
  Serial.println("New firmware confirmed");
}

bool FirmwareGuard::on_trial()
{
  return m_on_trial;
}

bool FirmwareGuard::rolled_back()
{
  return esp_ota_get_last_invalid_partition() != NULL;
}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
