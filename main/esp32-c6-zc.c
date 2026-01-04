/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * Zigbee Gateway Example
 *
 * This example code is in the Public Domain (or CC0 licensed, at your option.)
 *
 * Unless required by applicable law or agreed to in writing, this
 * software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 * CONDITIONS OF ANY KIND, either express or implied.
 */
#include "esp_check.h"
#include "esp_log.h"
#include "esp_zigbee_type.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "zigbee_driver.h"
#include <string.h>

static const char *TAG = "ESP_ZB_GATEWAY";

void app_main(void) {
  ESP_ERROR_CHECK(nvs_flash_init());
  zigbee_init();

  esp_zb_ep_list_t *ep_list = esp_zb_ep_list_create();
  esp_zb_cluster_list_t *cluster_list = esp_zb_zcl_cluster_list_create();
  esp_zb_endpoint_config_t endpoint_config = {
      .endpoint = ESP_ZB_GATEWAY_ENDPOINT,
      .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
      .app_device_id = ESP_ZB_HA_COMBINED_INTERFACE_DEVICE_ID,
      .app_device_version = 0,
  };

  esp_zb_attribute_list_t *basic_cluster = esp_zb_basic_cluster_create(NULL);
  esp_zb_basic_cluster_add_attr(basic_cluster,
                                ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID,
                                ESP_MANUFACTURER_NAME);
  esp_zb_basic_cluster_add_attr(basic_cluster,
                                ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID,
                                ESP_MODEL_IDENTIFIER);
  esp_zb_cluster_list_add_basic_cluster(cluster_list, basic_cluster,
                                        ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
  esp_zb_cluster_list_add_identify_cluster(cluster_list,
                                           esp_zb_identify_cluster_create(NULL),
                                           ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

  esp_zb_attribute_list_t *binary_input_client =
      esp_zb_zcl_attr_list_create(ESP_ZB_ZCL_CLUSTER_ID_BINARY_INPUT);
  esp_zb_cluster_list_add_binary_input_cluster(
      cluster_list, binary_input_client,
      ESP_ZB_ZCL_CLUSTER_CLIENT_ROLE); // CLIENT ROLE!
                                       //
  bool sensor = false;
  ESP_ERROR_CHECK(esp_zb_cluster_add_attr(
      binary_input_client, ESP_ZB_ZCL_CLUSTER_ID_BINARY_INPUT, 0x0056,
      ESP_ZB_ZCL_ATTR_TYPE_BOOL,
      ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE | ESP_ZB_ZCL_ATTR_ACCESS_REPORTING,
      &sensor));
  esp_zb_ep_list_add_ep(ep_list, cluster_list, endpoint_config);

  esp_zb_device_register(ep_list);

  zigbee_start();
}
