/* ============================ INCLUDES ============================ */
#include "esp_zigbee_core.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "esp_zigbee_core.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ha/esp_zigbee_ha_standard.h"
#include "string.h"
#include "zboss_api.h"
#include "zigbee_driver.h"
#include <esp_sleep.h>

/* ============================ CONSTANTS ============================ */
static const char *TAG = "ZB_BIND_REPORT";

/* ============================ TYPEDEFS ============================ */

typedef struct {
  uint16_t short_addr;
  esp_zb_ieee_addr_t ieee_addr;
  uint8_t endpoint;
  uint16_t cluster_id;
} device_discovery_ctx_t;

/* ============================ STATIC VARIABLES ============================ */

/* ============================ PRIVATE FUNCTIONS =========================== */
static void active_ep_cb(esp_zb_zdp_status_t zdo_status, uint8_t ep_count,
                         uint8_t *ep_id_list, void *user_ctx);

static void simple_desc_cb(esp_zb_zdp_status_t status,
                           esp_zb_af_simple_desc_1_1_t *simple_desc,
                           void *user_ctx);

/* ============================ PUBLIC VARIABLES ============================ */

/* =========================== FUNCTIONS ============================ */

/**
 * @brief Handle Discover Attributes Response and configure reporting
 *
 */
esp_err_t configure_reporting_discovered_attribute(const void *message) {
  if (!message) {
    return ESP_ERR_INVALID_ARG;
  }

  esp_zb_zcl_cmd_discover_attributes_resp_message_t *resp =
      (esp_zb_zcl_cmd_discover_attributes_resp_message_t *)message;

  // Check if discovery was successful
  if (resp->info.status != ESP_ZB_ZCL_STATUS_SUCCESS) {
    ESP_LOGW(TAG, "Discover attributes failed with status: 0x%02x",
             resp->info.status);
    return ESP_FAIL;
  }

  // Extract source information
  uint16_t addr = resp->info.src_address.u.short_addr;
  uint8_t endpoint = resp->info.src_endpoint;
  uint16_t cluster_id = resp->info.cluster;

  ESP_LOGI(TAG,
           "Discovered attributes for device 0x%04x EP%d cluster 0x%04x %s",
           addr, endpoint, cluster_id,
           resp->is_completed ? "(complete)" : "(partial)");

  // Count total attributes (no access field anymore, so we configure all of
  // them)
  int attr_count = 0;
  esp_zb_zcl_disc_attr_variable_t *var = resp->variables;

  while (var) {
    attr_count++;
    var = var->next;
  }

  if (attr_count == 0) {
    ESP_LOGI(TAG, " No attributes found in cluster 0x%04x", cluster_id);
    return ESP_OK;
  }

  ESP_LOGI(TAG, "  Found %d attribute%s", attr_count,
           attr_count == 1 ? "" : "s");

  // Allocate memory for config report records
  //  esp_zb_zcl_config_report_record_t *records =
  //      malloc(sizeof(esp_zb_zcl_config_report_record_t) * attr_count);
  //
  //  if (!records) {
  //    ESP_LOGE(TAG, "Failed to allocate memory for %d records", attr_count);
  //    return ESP_ERR_NO_MEM;
  //  }
  //
  //  // Build records for all discovered attributes
  //  int idx = 0;
  //  var = resp->variables;
  //  bool default_bool = false;
  //  int16_t local_temp_change = 100;
  //  int16_t outdoor_temp_change = 50;
  //  while (var) {
  //    ESP_LOGI(TAG, "Attribute: ID=0x%04x Type=0x%02x", var->attr_id,
  //             var->data_type);
  //    if (var->data_type == ESP_ZB_ZCL_ATTR_TYPE_BOOL) {
  //      records[idx] = (esp_zb_zcl_config_report_record_t){
  //          .direction = ESP_ZB_ZCL_REPORT_DIRECTION_SEND,
  //          .attributeID = var->attr_id,
  //          .attrType = var->data_type,
  //          .min_interval = 0,   // Report at most every 1 second
  //          .max_interval = 300, // Report at least every 5 minutes
  //          .reportable_change = &default_bool,
  //      };
  //      idx++;
  //    }
  //    var = var->next;
  //  }
  //
  //  // Build config report command
  //  esp_zb_zcl_config_report_cmd_t config_cmd = {
  //      .zcl_basic_cmd =
  //          {
  //              .dst_addr_u.addr_short = addr,
  //              .dst_endpoint = endpoint,
  //              .src_endpoint = ESP_ZB_GATEWAY_ENDPOINT,
  //          },
  //      .address_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT,
  //      .clusterID = cluster_id,
  //      .record_number = attr_count,
  //      .record_field = records,
  //  };
  //
  //  // Send configure reporting command
  //  esp_zb_lock_acquire(portMAX_DELAY);
  //  esp_zb_zcl_config_report_cmd_req(&config_cmd);
  //  esp_zb_lock_release();
  //
  //
  // // Cleanup
  //  free(records);

  esp_zb_zcl_config_report_cmd_t report_cmd = {0};
  int16_t local_temp_change = 100;
  int16_t outdoor_temp_change = 50;
  bool bool_change = 0;
  report_cmd.zcl_basic_cmd.dst_addr_u.addr_short = addr;
  report_cmd.zcl_basic_cmd.dst_endpoint = endpoint;
  report_cmd.zcl_basic_cmd.src_endpoint = 1;
  report_cmd.address_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT;
  report_cmd.clusterID = ESP_ZB_ZCL_CLUSTER_ID_BINARY_INPUT;

  esp_zb_zcl_config_report_record_t records[] = {
      {
          .direction = ESP_ZB_ZCL_REPORT_DIRECTION_RECV,
          .attributeID = ESP_ZB_ZCL_ATTR_BINARY_INPUT_PRESENT_VALUE_ID,
          .attrType = ESP_ZB_ZCL_ATTR_TYPE_BOOL,
          .min_interval = 0,
          .max_interval = 0,
          .reportable_change = &bool_change,
      },
  };
  report_cmd.record_number =
      sizeof(records) / sizeof(esp_zb_zcl_config_report_record_t);
  report_cmd.record_field = records;
  esp_zb_lock_acquire(portMAX_DELAY);
  esp_zb_zcl_config_report_cmd_req(&report_cmd);
  esp_zb_lock_release();

  // Note: If is_completed is 0, there are more attributes to discover
  // You might want to send another discovery request with a higher
  // start_attr_id
  if (!resp->is_completed) {
    ESP_LOGW(TAG, " Discovery incomplete - more attributes available");
    // Could implement pagination here if needed
  }

  return ESP_OK;
}

void bind_cb(esp_zb_zdp_status_t zdo_status, void *user_ctx) {
  if (zdo_status != ESP_ZB_ZDP_STATUS_SUCCESS) {
    ESP_LOGW(TAG, "Bind request failed with status: 0x%02x", zdo_status);
    return;
  }
  ESP_LOGI(TAG, "Bind request successful");
}

/**
 * @brief Callback for simple descriptor discovery
 *
 */
static void simple_desc_cb(esp_zb_zdp_status_t status,
                           esp_zb_af_simple_desc_1_1_t *simple_desc,
                           void *user_ctx) {
  /** Simple descriptor callback
   *
   * @brief A ZDO simple descriptor request callback for user to get simple desc
   * info.
   *
   * @note User's callback get response from the remote device that local node
   * wants to get simple desc.
   *
   * @param[in] zdo_status The ZDO response status, refer to `esp_zb_zdp_status`
   * @param[in] simple_desc  A pointer to the simple desc @ref
   * esp_zb_af_simple_desc_1_1_s
   * @param[in] user_ctx  User information context, set in
   * `esp_zb_zdo_simple_desc_req()`
   *
   */
  if (status != ESP_ZB_ZDP_STATUS_SUCCESS) {
    ESP_LOGW(TAG, "Simple descriptor request failed");
    ESP_LOGW(TAG, "%2x", status);
    free(user_ctx);
    return;
  }

  if (!simple_desc) {
    ESP_LOGW(TAG, "No descritior provided");
    free(user_ctx);
    return;
  }
  device_discovery_ctx_t *base_ctx = (device_discovery_ctx_t *)user_ctx;
  uint8_t endpoint = simple_desc->endpoint;

  ESP_LOGD(TAG, "Endpoint %d: Profile 0x%04x, Device 0x%04x", endpoint,
           simple_desc->app_profile_id, simple_desc->app_device_id);
  ESP_LOGD(TAG, "  Input clusters: %d, Output clusters: %d",
           simple_desc->app_input_cluster_count,
           simple_desc->app_output_cluster_count);

  uint8_t input_count = simple_desc->app_input_cluster_count;
  uint8_t output_count = simple_desc->app_output_cluster_count;
  uint16_t *cluster_list = simple_desc->app_cluster_list;

  for (int i = 0; i < input_count; i++) {
    uint16_t cluster_id = cluster_list[i];

    // Bind the cluster
    esp_zb_zdo_bind_req_param_t bind_req;
    esp_zb_ieee_addr_t local_ieee;
    esp_zb_get_long_address(local_ieee);

    bind_req.req_dst_addr = base_ctx->short_addr; // Short address of ED
    bind_req.src_endp = endpoint;                 // Source endpoint on ED
    bind_req.dst_endp = endpoint;     // Destination endpoint (usually same)
    bind_req.cluster_id = cluster_id; // e.g., ESP_ZB_ZCL_CLUSTER_ID_ON_OFF
    bind_req.dst_addr_mode = ESP_ZB_ZDO_BIND_DST_ADDR_MODE_64_BIT_EXTENDED;
    memcpy(bind_req.src_address, base_ctx->ieee_addr,
           sizeof(esp_zb_ieee_addr_t));
    memcpy(bind_req.dst_address_u.addr_long, local_ieee,
           sizeof(esp_zb_ieee_addr_t));

    esp_zb_lock_acquire(portMAX_DELAY);
    esp_zb_zdo_device_bind_req(&bind_req, bind_cb, NULL);
    esp_zb_lock_release();

    //    // Discover attributes - response comes to action callback
    //    esp_zb_zcl_disc_attr_cmd_t disc_cmd = {
    //        .zcl_basic_cmd.dst_addr_u.addr_short = base_ctx->short_addr,
    //        .zcl_basic_cmd.dst_endpoint = endpoint,
    //        .zcl_basic_cmd.src_endpoint = ESP_ZB_GATEWAY_ENDPOINT,
    //        .address_mode = ESP_ZB_APS_ADDR_MODE_16_ENDP_PRESENT,
    //        .cluster_id = cluster_id,
    //        .start_attr_id = 0x0000,
    //        .max_attr_number = 0xFF,
    //        .direction = ESP_ZB_ZCL_CMD_DIRECTION_TO_SRV,
    //    };
    //
    //    esp_zb_lock_acquire(portMAX_DELAY);
    //    esp_zb_zcl_disc_attr_cmd_req(&disc_cmd);
    //    esp_zb_lock_release();
  }

  free(base_ctx);
}

/**
 * @brief Callback for active endpoint discovery
 *
 */
// Callback for active endpoint discovery
static void active_ep_cb(esp_zb_zdp_status_t zdo_status, uint8_t ep_count,
                         uint8_t *ep_id_list, void *user_ctx) {
  /** Active endpoint callback
   *
   * @brief A ZDO active endpoint request callback for user to get response
   * info.
   *
   * @note User's callback get response from the remote device that local node
   * wants to get active endpoint.
   *
   * @param[in] zdo_status The ZDO response status, refer to `esp_zb_zdp_status`
   * @param[in] ep_count  A number of active endpoint
   * @param[in] ep_id_list A pointer of the endpoint id list
   * @param[in] user_ctx  User information context, set in
   * `esp_zb_zdo_active_ep_req()`
   *
   */
  if (zdo_status != ESP_ZB_ZDP_STATUS_SUCCESS || !ep_id_list) {
    ESP_LOGW(TAG, "Active endpoint request failed: status 0x%x", zdo_status);
    free(user_ctx);
    return;
  }

  device_discovery_ctx_t *base_ctx = (device_discovery_ctx_t *)user_ctx;
  ESP_LOGI(TAG, "Device 0x%04x has %d active endpoints", base_ctx->short_addr,
           ep_count);

  // Request simple descriptor for each endpoint
  for (int i = 0; i < ep_count; i++) {
    uint8_t endpoint = ep_id_list[i];
    ESP_LOGI(TAG, "Querying endpoint %d...", endpoint);

    device_discovery_ctx_t *ctx = malloc(sizeof(device_discovery_ctx_t));
    if (ctx) {
      memcpy(ctx, base_ctx, sizeof(device_discovery_ctx_t));

      esp_zb_zdo_simple_desc_req_param_t req = {
          .addr_of_interest = base_ctx->short_addr,
          .endpoint = endpoint,
      };
      ESP_LOGI(TAG, "Short addr: 0x%04x, endpoint: %d", base_ctx->short_addr,
               endpoint);
      esp_zb_lock_acquire(portMAX_DELAY);
      esp_zb_zdo_simple_desc_req(&req, simple_desc_cb, ctx);
      esp_zb_lock_release();
    }
  }

  free(base_ctx);
}

/**
 * @brief Start auto-binding and reporting configuration for a new device
 *
 */
void auto_bind_and_configure_device(uint16_t short_addr) {
  ESP_LOGI(TAG, "Auto-discovery for device 0x%04x", short_addr);

  // Allocate context for callbacks
  device_discovery_ctx_t *ctx = malloc(sizeof(device_discovery_ctx_t));
  if (!ctx) {
    ESP_LOGE(TAG, "Failed to allocate memory for device context");
    return;
  }

  ctx->short_addr = short_addr;
  esp_zb_ieee_address_by_short(short_addr, ctx->ieee_addr);

  // Send request for active endpoints
  esp_zb_zdo_active_ep_req_param_t req = {
      .addr_of_interest = short_addr,
  };

  esp_zb_lock_acquire(portMAX_DELAY);
  esp_zb_zdo_active_ep_req(&req, active_ep_cb, ctx);
  esp_zb_lock_release();
}
