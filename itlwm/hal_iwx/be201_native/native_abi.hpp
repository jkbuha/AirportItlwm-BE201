// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
// Verbatim wire declarations from CachyOS/linux tag cachyos-7.2.9-2,
// commit09bc889a111715e4509b3819b628c9b9d9d09a0b. Generated; do not hand-edit.
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifndef __packed
#define __packed __attribute__((packed))
#endif
namespace be201_native {
typedef uint8_t u8; typedef uint16_t __le16; typedef uint32_t __le32; typedef unsigned long long __le64;
#define IWL_MAX_DRAM_ENTRY 64
#define IWL_NUM_DRAM_FSEQ_ENTRIES 8
#define IWL_TFH_NUM_TBS 25

// pcie/iwl-context-info.h
struct iwl_context_info_dram_nonfseq {
	__le64 umac_img[IWL_MAX_DRAM_ENTRY];
	__le64 lmac_img[IWL_MAX_DRAM_ENTRY];
	__le64 virtual_img[IWL_MAX_DRAM_ENTRY];
} __packed;

// pcie/iwl-context-info-v2.h
struct iwl_prph_scratch_version {
	__le16 mac_id;
	__le16 version;
	__le16 size;
	__le16 reserved;
} __packed;
struct iwl_prph_scratch_control {
	__le32 control_flags;
	__le32 control_flags_ext;
} __packed;
struct iwl_prph_scratch_pnvm_cfg {
	__le64 pnvm_base_addr;
	__le32 pnvm_size;
	__le32 reserved;
} __packed;
struct iwl_prph_scratch_hwm_cfg {
	__le64 hwm_base_addr;
	__le32 hwm_size;
	__le32 debug_token_config;
} __packed;
struct iwl_prph_scratch_rbd_cfg {
	__le64 free_rbd_addr;
	__le32 reserved;
} __packed;
struct iwl_prph_scratch_uefi_cfg {
	__le64 base_addr;
	__le32 size;
	__le32 reserved;
} __packed;
struct iwl_prph_scratch_step_cfg {
	__le32 mbx_addr_0;
	__le32 mbx_addr_1;
} __packed;
struct iwl_prph_scratch_ctrl_cfg {
	struct iwl_prph_scratch_version version;
	struct iwl_prph_scratch_control control;
	struct iwl_prph_scratch_pnvm_cfg pnvm_cfg;
	struct iwl_prph_scratch_hwm_cfg hwm_cfg;
	struct iwl_prph_scratch_rbd_cfg rbd_cfg;
	struct iwl_prph_scratch_uefi_cfg reduce_power_cfg;
	struct iwl_prph_scratch_step_cfg step_cfg;
} __packed;
struct iwl_context_info_dram_fseq {
	struct iwl_context_info_dram_nonfseq common;
	__le64 fseq_img[IWL_NUM_DRAM_FSEQ_ENTRIES];
} __packed;
struct iwl_prph_scratch {
	struct iwl_prph_scratch_ctrl_cfg ctrl_cfg;
	__le32 fseq_override;
	__le32 step_analog_params;
	__le32 reserved[8];
	struct iwl_context_info_dram_fseq dram;
} __packed;
struct iwl_prph_info {
	__le32 boot_stage_mirror;
	__le32 ipc_status_mirror;
	__le32 sleep_notif;
	__le32 reserved;
} __packed;
struct iwl_context_info_v2 {
	__le16 version;
	__le16 size;
	__le32 config;
	__le64 prph_info_base_addr;
	__le64 cr_head_idx_arr_base_addr;
	__le64 tr_tail_idx_arr_base_addr;
	__le64 cr_tail_idx_arr_base_addr;
	__le64 tr_head_idx_arr_base_addr;
	__le16 cr_idx_arr_size;
	__le16 tr_idx_arr_size;
	__le64 mtr_base_addr;
	__le64 mcr_base_addr;
	__le16 mtr_size;
	__le16 mcr_size;
	__le16 mtr_doorbell_vec;
	__le16 mcr_doorbell_vec;
	__le16 mtr_msi_vec;
	__le16 mcr_msi_vec;
	u8 mtr_opt_header_size;
	u8 mtr_opt_footer_size;
	u8 mcr_opt_header_size;
	u8 mcr_opt_footer_size;
	__le16 msg_rings_ctrl_flags;
	__le16 prph_info_msi_vec;
	__le64 prph_scratch_base_addr;
	__le32 prph_scratch_size;
	__le32 reserved;
} __packed;

// pcie/gen1_2/internal.h
struct iwl_rx_transfer_desc {
	__le16 rbid;
	__le16 reserved[3];
	__le64 addr;
} __packed;
struct iwl_rx_completion_desc_bz {
	__le16 rbid;
	u8 flags;
	u8 reserved[1];
} __packed;

// iwl-fh.h
struct iwl_tfh_tb {
	__le16 tb_len;
	__le64 addr;
} __packed;
struct iwl_tfh_tfd {
	__le16 num_tbs;
	struct iwl_tfh_tb tbs[IWL_TFH_NUM_TBS];
	__le32 __pad;
} __packed;

// fw/api/cmdhdr.h
struct iwl_cmd_header_wide {
	u8 cmd;
	u8 group_id;
	__le16 sequence;
	__le16 length;
	u8 reserved;
	u8 version;
} __packed;

// fw/api/alive.h
struct iwl_lmac_debug_addrs {
	__le32 error_event_table_ptr;	/* SRAM address for error log */
	__le32 log_event_table_ptr;	/* SRAM address for LMAC event log */
	__le32 cpu_register_ptr;
	__le32 dbgm_config_ptr;
	__le32 alive_counter_ptr;
	__le32 scd_base_ptr;		/* SRAM address for SCD */
	__le32 st_fwrd_addr;		/* pointer to Store and forward */
	__le32 st_fwrd_size;
} __packed;
struct iwl_lmac_alive {
	__le32 ucode_major;
	__le32 ucode_minor;
	u8 ver_subtype;
	u8 ver_type;
	u8 mac;
	u8 opt;
	__le32 timestamp;
	struct iwl_lmac_debug_addrs dbg_ptrs;
} __packed;
struct iwl_umac_debug_addrs {
	__le32 error_info_addr;		/* SRAM address for UMAC error log */
	__le32 dbg_print_buff_addr;
} __packed;
struct iwl_umac_alive {
	__le32 umac_major;		/* UMAC version: major */
	__le32 umac_minor;		/* UMAC version: minor */
	struct iwl_umac_debug_addrs dbg_ptrs;
} __packed;
struct iwl_sku_id {
	__le32 data[3];
} __packed;
struct iwl_imr_alive_info {
	__le64 base_addr;
	__le32 size;
	__le32 enabled;
} __packed;
struct iwl_alive_ntf {
	__le16 status;
	__le16 flags;
	struct iwl_lmac_alive lmac_data[2];
	struct iwl_umac_alive umac_data;
	struct iwl_sku_id sku_id;
	struct iwl_imr_alive_info imr;
	__le64 platform_id;
} __packed;

} // namespace be201_native
using be201_native::iwl_context_info_dram_nonfseq;
using be201_native::iwl_prph_scratch_version;
using be201_native::iwl_prph_scratch_control;
using be201_native::iwl_prph_scratch_pnvm_cfg;
using be201_native::iwl_prph_scratch_hwm_cfg;
using be201_native::iwl_prph_scratch_rbd_cfg;
using be201_native::iwl_prph_scratch_uefi_cfg;
using be201_native::iwl_prph_scratch_step_cfg;
using be201_native::iwl_prph_scratch_ctrl_cfg;
using be201_native::iwl_context_info_dram_fseq;
using be201_native::iwl_prph_scratch;
using be201_native::iwl_prph_info;
using be201_native::iwl_context_info_v2;
using be201_native::iwl_rx_transfer_desc;
using be201_native::iwl_rx_completion_desc_bz;
using be201_native::iwl_tfh_tb;
using be201_native::iwl_tfh_tfd;
using be201_native::iwl_cmd_header_wide;
using be201_native::iwl_lmac_debug_addrs;
using be201_native::iwl_lmac_alive;
using be201_native::iwl_umac_debug_addrs;
using be201_native::iwl_umac_alive;
using be201_native::iwl_sku_id;
using be201_native::iwl_imr_alive_info;
using be201_native::iwl_alive_ntf;
