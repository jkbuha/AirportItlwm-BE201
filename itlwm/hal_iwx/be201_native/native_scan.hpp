#pragma once
#include "native_abi.hpp"
namespace be201_scan {
using be201_native::u8;
using be201_native::__le16;
using be201_native::__le32;
using be201_native::__le64;
#define IEEE80211_MAX_SSID_LEN 32
#define ETH_ALEN 6
#define PROBE_OPTION_MAX		20
#define SCAN_SHORT_SSID_MAX_SIZE        8
#define SCAN_BSSID_MAX_SIZE             16
#define SCAN_OFFLOAD_PROBE_REQ_SIZE	512
#define SCAN_NUM_BAND_PROBE_DATA_V_2	3
#define IWL_MAX_SCHED_SCAN_PLANS 2
#define SCAN_TWO_LMACS 2
#define SCAN_MAX_NUM_CHANS_V4 68
struct iwl_ssid_ie {
	u8 id;
	u8 len;
	u8 ssid[IEEE80211_MAX_SSID_LEN];
} __packed;
struct iwl_scan_probe_segment {
	__le16 offset;
	__le16 len;
} __packed;
struct iwl_scan_probe_req {
	struct iwl_scan_probe_segment mac_header;
	struct iwl_scan_probe_segment band_data[SCAN_NUM_BAND_PROBE_DATA_V_2];
	struct iwl_scan_probe_segment common_data;
	u8 buf[SCAN_OFFLOAD_PROBE_REQ_SIZE];
} __packed;
struct  iwl_scan_channel_cfg_umac {
#define IWL_CHAN_CFG_FLAGS_BAND_POS 30
	__le32 flags;
	u8 channel_num;

	/* All versions are of the same size, so use a union without adjusting
	 * the command size later
	 */
	union {
		struct {
			u8 iter_count;
			__le16 iter_interval;
		} __packed v1;  /* SCAN_CHANNEL_CONFIG_API_S_VER_1 */
		struct {
			u8 band;
			u8 iter_count;
			u8 iter_interval;
		} __packed v2; /* SCAN_CHANNEL_CONFIG_API_S_VER_2
				* SCAN_CHANNEL_CONFIG_API_S_VER_3
				* SCAN_CHANNEL_CONFIG_API_S_VER_4
				*/
		struct {
			u8 psd_20;
			u8 iter_count;
			u8 iter_interval;
		} __packed v5;  /* SCAN_CHANNEL_CONFIG_API_S_VER_5 */
	} __packed;
} __packed;
struct iwl_scan_umac_schedule {
	__le16 interval;
	u8 iter_count;
	u8 reserved;
} __packed;
struct iwl_scan_probe_params_v4 {
	struct iwl_scan_probe_req preq;
	u8 short_ssid_num;
	u8 bssid_num;
	__le16 reserved;
	struct iwl_ssid_ie direct_scan[PROBE_OPTION_MAX];
	__le32 short_ssid[SCAN_SHORT_SSID_MAX_SIZE];
	u8 bssid_array[SCAN_BSSID_MAX_SIZE][ETH_ALEN];
} __packed;
struct iwl_scan_channel_params_v8 {
	u8 flags;
	u8 count;
	u8 n_aps_override[2];
	struct iwl_scan_channel_cfg_umac channel_config[SCAN_MAX_NUM_CHANS_V4];
} __packed;
struct iwl_scan_general_params_v11 {
	__le16 flags;
	u8 reserved;
	u8 scan_start_mac_or_link_id;
	u8 active_dwell[SCAN_TWO_LMACS];
	u8 adwell_default_2g;
	u8 adwell_default_5g;
	u8 adwell_default_social_chn;
	u8 flags2;
	__le16 adwell_max_budget;
	__le32 max_out_of_time[SCAN_TWO_LMACS];
	__le32 suspend_time[SCAN_TWO_LMACS];
	__le32 scan_priority;
	u8 passive_dwell[SCAN_TWO_LMACS];
	u8 num_of_fragments[SCAN_TWO_LMACS];
} __packed;
struct iwl_scan_periodic_parms_v1 {
	struct iwl_scan_umac_schedule schedule[IWL_MAX_SCHED_SCAN_PLANS];
	__le16 delay;
	__le16 reserved;
} __packed;
struct iwl_scan_req_params_v18 {
	struct iwl_scan_general_params_v11 general_params;
	struct iwl_scan_channel_params_v8 channel_params;
	struct iwl_scan_periodic_parms_v1 periodic_params;
	struct iwl_scan_probe_params_v4 probe_params;
} __packed;
struct iwl_scan_req_umac_v18 {
	__le32 uid;
	__le32 ooc_priority;
	struct iwl_scan_req_params_v18 scan_params;
} __packed;
}
