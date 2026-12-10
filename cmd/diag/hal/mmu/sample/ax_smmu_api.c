/*
 * Copyright (c) 2021-26 Axiado Corporation (or its affiliates). All rights reserved.
 */
#include "ax_hal_inc.h"

/**
 * @brief This function returns the base address for the SMMU IP block
 * 
 * @param smmu_ip SMMU IP block for which base address will be returned
 * @param base_address base address for the SMMU IP block
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when the SMMU IP block number is invalid
 * @param AX_STATUS_NULL_POINTER when the reference to base address is invalid
 * @param AX_STATUS_SUCCESS
 */
static AX_STATUS ax_smmu_ip_2_base_address(uint32_t smmu_ip, uint32_t *base_address)
{
	/* validate parameter */
	if (smmu_ip >= AX_SMMU_MAX_EN) {
		AX_LOG_ERR("Invalid SMMU IP block\n, IP = %d\n", smmu_ip);
		return AX_STATUS_INVALID_PARAMETER;
	}

	if (NULL == base_address) {
		AX_LOG_ERR("Reference to base address pointer is NULL\n");
		return AX_STATUS_NULL_POINTER;
	}

	/* Find the base address for the SMMU IP block */
	switch (smmu_ip) {
	case AX_SMMU_DISP_EN:
	case AX_SMMU_GPU_EN:
		*base_address = AX3000_CSR_BASE_DISP_SMMU;
		break;

	case AX_SMMU_DMA_EN:
		*base_address = AX3000_CSR_BASE_ADRS_SMMU;
		break;

	case AX_SMMU_FWL_EN:
	case AX_SMMU_FWL_M55_EN:
		*base_address = AX3000_CSR_BASE_FWL_SMMU;
		break;

	case AX_SMMU_HCP_EN:
		*base_address = AX3000_CSR_BASE_HCP_SMMU;
		break;

	case AX_SMMU_ML0_M55_EN:
	case AX_SMMU_ML0_NPU0_EN:
	case AX_SMMU_ML0_NPU1_EN:
		*base_address = AX3000_CSR_BASE_ML0_SMMU;
		break;

	case AX_SMMU_ML1_M55_EN:
	case AX_SMMU_ML1_NPU0_EN:
	case AX_SMMU_ML1_NPU1_EN:
		*base_address = AX3000_CSR_BASE_ML1_SMMU;
		break;

	case AX_SMMU_ML2_M55_EN:
	case AX_SMMU_ML2_NPU0_EN:
	case AX_SMMU_ML2_NPU1_EN:
		*base_address = AX3000_CSR_BASE_ML2_SMMU;
		break;

	case AX_SMMU_ML3_M55_EN:
	case AX_SMMU_ML3_NPU0_EN:
	case AX_SMMU_ML3_NPU1_EN:
		*base_address = AX3000_CSR_BASE_ML3_SMMU;
		break;

	case AX_SMMU_PCIEX1_EN:
		*base_address = AX3000_CSR_BASE_PCIE_X1_SMMU;
		break;

	case AX_SMMU_PCIEX2_EN:
		*base_address = AX3000_CSR_BASE_PCIE_X2_SMMU;
		break;

	case AX_SMMU_EMMC_EN:
	case AX_SMMU_SDIO_EN:
		*base_address = AX3000_CSR_BASE_SP_SMMU;
		break;

	case AX_SMMU_USB3_0_EN:
	case AX_SMMU_USB3_1_EN:
	case AX_SMMU_USB2_0_EN:
	case AX_SMMU_USB2_1_EN:
	case AX_SMMU_USB2_2_EN:
	case AX_SMMU_USB2_3_EN:
		*base_address = AX3000_CSR_BASE_USB_SMMU;
		break;

	case AX_SMMU_R52_EN:
		*base_address = AX3000_CSR_BASE_ADRS_R52_SMMU;
		break;

	default:
		*base_address = AX3000_CSR_BASE_ADRS_SMMU;
	}

	return AX_STATUS_SUCCESS;
}

/**
 * @brief This function returns the stream id for the requested SMMU IP block
 * 
 * @param smmu_ip SMMU IP block for which base address will be returned
 * @param stream_id stream id for the SMMU IP block
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when the SMMU IP block number is invalid
 * @param AX_STATUS_NULL_POINTER when the reference to base address is invalid
 * @param AX_STATUS_SUCCESS
 */
static AX_STATUS ax_smmu_ip_2_stream_id(uint32_t smmu_ip, uint32_t *stream_id)
{
	/* Validate parameter */
	if (smmu_ip >= AX_SMMU_MAX_EN) {
		AX_LOG_ERR("Invalid SMMU IP block\n, IP = %d\n", smmu_ip);
		return AX_STATUS_INVALID_PARAMETER;
	}

	if (NULL == stream_id) {
		AX_LOG_ERR("Reference to stream id pointer is NULL\n");
		return AX_STATUS_NULL_POINTER;
	}

	/* return the stream id for the SMMU IP block */
	switch (smmu_ip) {
	case AX_SMMU_USB3_1_EN:
	case AX_SMMU_DISP_EN:
	case AX_SMMU_FWL_M55_EN:
	case AX_SMMU_ML0_NPU0_EN:
	case AX_SMMU_ML1_NPU0_EN:
	case AX_SMMU_ML2_NPU0_EN:
	case AX_SMMU_ML3_NPU0_EN:
	case AX_SMMU_SDIO_EN:
		*stream_id = AX_SMMU_STREAM_ID_1_VAL;
		break;

	case AX_SMMU_USB2_0_EN:
	case AX_SMMU_ML0_NPU1_EN:
	case AX_SMMU_ML1_NPU1_EN:
	case AX_SMMU_ML2_NPU1_EN:
	case AX_SMMU_ML3_NPU1_EN:
		*stream_id = AX_SMMU_STREAM_ID_2_VAL;
		break;

	case AX_SMMU_USB2_1_EN:
		*stream_id = AX_SMMU_STREAM_ID_3_VAL;
		break;

	case AX_SMMU_USB2_2_EN:
		*stream_id = AX_SMMU_STREAM_ID_4_VAL;
		break;

	case AX_SMMU_USB2_3_EN:
		*stream_id = AX_SMMU_STREAM_ID_5_VAL;
		break;

#if defined(CONFIG_AX3000_REV_ULTRA)
	case AX_SMMU_R52_EN:
		*stream_id = AX_SMMU_STREAM_ID_6_VAL;
		break;
#endif /* CONFIG_AX3000_REV_ULTRA */

	default:
		*stream_id = AX_SMMU_STREAM_ID_0_VAL;
		break;
	}

	return AX_STATUS_SUCCESS;
}

/**
 * @brief This function configures the secure configuration register. 
 *        SCR0 provides configuration for non-secure transactions,
 *        and some secure state controls of non-secure transactions.
 * 
 * @param base_address base address of SMMU IP block
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_SUCCESS when SCR0 is configured successfully
 */
static AX_STATUS ax_smmu_config_scr0(uint32_t base_address)
{
	/* Validate base address */
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_ERR("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	AX_BASE_WRITE_REG32(base_address, REG_SMMU_SEC_SCR0_ADRS_OFFSET, USFCFG);

	return AX_STATUS_SUCCESS;
}

/**
 * @brief This function configures the secure configuration register. SCR1 provides top-level secure control of the SMMU
 * 
 * @param base_address base address of SMMU IP block
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_SUCCESS when SCR1 is configured successfully
 */
static AX_STATUS ax_smmu_config_scr1(uint32_t base_address)
{
	uint32_t read_back = 0x0;

	/* Validate base address */
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_ERR("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	read_back = AX_BASE_READ_REG32(base_address, REG_SMMU_SEC_SCR1_ADRS_OFFSET);
	AX_BASE_WRITE_REG32(base_address, REG_SMMU_SEC_SCR1_ADRS_OFFSET, (read_back & AX_SMMU_SCR1_MASK));

	return AX_STATUS_SUCCESS;
}

/**
 * @brief This function configures the Stream to context registers. S2CR specifies an initial context 
 *        for processing a transaction, where the transaction matches the stream mapping group that 
 *        register belongs to.
 * 
 * @param base_address base address of SMMU IP block
 * @param context_bank context bank index which will be used for accessing the required S2CR register 
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE)
 * @param AX_STATUS_OUT_OF_BOUNDS when context bank number is invalid
 * @param AX_STATUS_SUCCESS when SCR1 is configured successfully 
 */
static AX_STATUS ax_smmu_config_s2cr(uint32_t base_address, uint32_t context_bank)
{
	/* Validate base address */
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_ERR("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	if (AX_MAX_NUM_CONTEXT_BANK <= context_bank) {
		AX_LOG_ERR("Invalid Context bank = %ld\n", context_bank);
		return AX_STATUS_OUT_OF_BOUNDS;
	}

	/* Configure Stream to context register with the context bank value 
	 * ARM recommends that: 
	 * RACFG is set to 0b11, indicating No Read-Allocate.
	 * WACFG is set to 0b11, indicating No Write-Allocate.
	 * TRANSIENTCFG is set to 0b10, indicating Non-transient.
	 */
	AX_BASE_WRITE_REG32(base_address, AX_SMMU_CB_REG_OFFSET(REG_SMMU_SEC_S2CR0_ADRS_OFFSET, context_bank),
						(S2CR_PRESET | context_bank));

	return AX_STATUS_SUCCESS;
}

/**
 * @brief This function configure the stream mapping register. 
 * SMR registers matches a transaction with a particular stream mapping register group.
 * 
 * @param base_address base address of the SMMU IP block
 * @param context_bank context bank index which will be used for accessing the required SMR register 
 * @param stream_id stream id that will used for stream to context mapping process
 * @param AX_STATUS_OUT_OF_BOUNDS when context bank number is invalid
 * @return AX_STATUS 
 */
static AX_STATUS ax_smmu_config_smr(uint32_t base_address, uint32_t context_bank, uint32_t stream_id)
{
	/* validate parameter */
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_ERR("Base address is not aligned, base = 0x%x is not aligned\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	if (AX_MAX_NUM_CONTEXT_BANK <= context_bank) {
		AX_LOG_ERR("Invalid Context bank = %ld\n", context_bank);
		return AX_STATUS_OUT_OF_BOUNDS;
	}

	/* Configure SMR with the stream id for the context bank */
	AX_BASE_WRITE_REG32(base_address, AX_SMMU_CB_REG_OFFSET(REG_SMMU_SEC_SMR0_ADRS_OFFSET, context_bank),
						stream_id);

	return AX_STATUS_SUCCESS;
}

/* This API clears the fault status registers, refer include/ax3000/ax_smmu_api.h for details */
AX_STATUS ax_smmu_clear_faults(uint32_t base_address, uint32_t context_bank)
{
	/* Validate parameter*/
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_ERR("Base address is not aligned, base = 0x%x is not aligned\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	if (AX_MAX_NUM_CONTEXT_BANK <= context_bank) {
		AX_LOG_ERR("Invalid Context bank = %ld\n", context_bank);
		return AX_STATUS_OUT_OF_BOUNDS;
	}

	/* A value of 1 written to any non-reserved bit clears that bit */
	AX_BASE_WRITE_REG32(base_address, AX_SMMU_CB_REG_OFFSET(REG_SMMU_SEC_CB0_FSR_ADRS_OFFSET, context_bank),
						CLEAR_ALL_FAULT);

	return AX_STATUS_SUCCESS;
}

/* This API clears the global fault status register for the SMMU, refer include/ax3000/smmu/ax_smmu_api.h for details */
AX_STATUS ax_smmu_clear_global_fault_status(uint32_t base_address)
{
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_ERR("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	AX_BASE_WRITE_REG32(base_address, REG_SMMU_SEC_SGFSR_ADRS_OFFSET, CLEAR_ALL_FAULT);
	AX_BASE_WRITE_REG32(base_address, REG_SMMU_NONSEC_GFSR_ADRS_OFFSET, CLEAR_ALL_FAULT);

	return AX_STATUS_SUCCESS;
}

/* 
 * This API clears the TLB entries from a prior use of the translation scheme, 
 * refer include/ax3000/smmu/ax_smmu_api.h for details
 */
AX_STATUS ax_smmu_invalidate_tlb(uint32_t base_address)
{
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_ERR("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	/* Invalidate TLB entries */
	AX_BASE_WRITE_REG32(base_address, REG_SMMU_SEC_STLBIALL_ADRS_OFFSET, 0x0);
	AX_BASE_WRITE_REG32(base_address, REG_SMMU_SEC_STLBIALLM_ADRS_OFFSET, 0x0);
	AX_BASE_WRITE_REG32(base_address, REG_SMMU_SEC_TLBIALLNSNH_ADRS_OFFSET, 0x0);

	return AX_STATUS_SUCCESS;
}

/* This function sets the MMU enable bit, , refer include/ax3000/smmu/ax_smmu_api.h for details */
AX_STATUS ax_smmu_set_enable(uint32_t base_address, uint32_t context_bank)
{
	/* Validate the parameters */
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_ERR("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	/* Check the context bank is valid or not */
	if (AX_MAX_NUM_CONTEXT_BANK <= context_bank) {
		AX_LOG_ERR("Invalid Context bank = %ld\n", context_bank);
		return AX_STATUS_OUT_OF_BOUNDS;
	}

	/* Enable MMU after programming done */
	AX_BASE_WRITE_REG32(base_address,
						AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_SCTLR_ADRS_OFFSET, context_bank),
						(CONTEXT_INTERRUPT_ENABLE | CONTEXT_FAULT_REPORT_ENABLE | MMU_ENABLE));

	return AX_STATUS_SUCCESS;
}

/* This function clear the MMU enable bit, , refer include/ax3000/smmu/ax_smmu_api.h for details */
AX_STATUS ax_smmu_clear_enable(uint32_t base_address, uint32_t context_bank)
{
	/* Validate the parameters */
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_DBG("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	/* Check the context bank is valid or not */
	if (context_bank >= AX_MAX_NUM_CONTEXT_BANK) {
		AX_LOG_ERR("Context Bank is invalid, context_bank = %ld\n", context_bank);
		return AX_STATUS_OUT_OF_BOUNDS;
	}

	/* Disable MMU */
	AX_BASE_WRITE_REG32(base_address,
						AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_SCTLR_ADRS_OFFSET, context_bank), HUPCF);

	return AX_STATUS_SUCCESS;
}

/* , refer include/ax3000/smmu/ax_smmu_api.h for details */
AX_STATUS ax_smmu_config_cb_attribute(uint32_t base_address, uint32_t context_bank, bool hypc)
{
	uint32_t cbar_val = 0x0;

	/* validate parameters */
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_DBG("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	/* Check the context bank is valid or not */
	if (AX_MAX_NUM_CONTEXT_BANK <= context_bank) {
		AX_LOG_ERR("Invalid Context bank = %ld\n", context_bank);
		return AX_STATUS_OUT_OF_BOUNDS;
	}

	/* Check if hypervisor mode is required*/
	cbar_val = (true == hypc) ? (TRANSLATION_CONTEXT_TYPE1 | HYPMODE) : TRANSLATION_CONTEXT_TYPE1;

	/* Set context attribute */
	AX_BASE_WRITE_REG32(base_address, AX_SMMU_CB_REG_OFFSET(REG_SMMU_SEC_CBAR0_ADRS_OFFSET, context_bank),
						cbar_val);

	/* Set virtual address width */
	AX_BASE_WRITE_REG32(base_address, AX_SMMU_CB_REG_OFFSET(REG_SMMU_SEC_CBA2R0_ADRS_OFFSET, context_bank),
						VA64);

	return AX_STATUS_SUCCESS;
}

/* This function sets the translation table base address, refer include/ax3000/smmu/ax_smmu_api.h for details */
AX_STATUS ax_smmu_config_ttbr(uint32_t base_address, uint32_t context_bank, uint32_t ttbr0_high,
							  uint32_t ttbr0_low, uint32_t ttbr1_high, uint32_t ttbr1_low)
{
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_DBG("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	/* Check the context bank is valid or not */
	if (AX_MAX_NUM_CONTEXT_BANK <= context_bank) {
		AX_LOG_ERR("Invalid Context bank = %ld\n", context_bank);
		return AX_STATUS_OUT_OF_BOUNDS;
	}

	AX_BASE_WRITE_REG32(base_address,
						AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_TTBR0_LOW_ADRS_OFFSET, context_bank),
						ttbr0_low);
	AX_BASE_WRITE_REG32(
		base_address,
		(AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_TTBR0_LOW_ADRS_OFFSET, context_bank) + OFFSET_INCREMENT),
		ttbr0_high);

	AX_BASE_WRITE_REG32(base_address,
						AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_TTBR1_LOW_ADRS_OFFSET, context_bank),
						ttbr1_low);
	AX_BASE_WRITE_REG32(
		base_address,
		(AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_TTBR1_LOW_ADRS_OFFSET, context_bank) + OFFSET_INCREMENT),
		ttbr1_high);

	/* Programming the secure CR0 register CPDByp=0 */
	AX_BASE_WRITE_REG32(base_address, REG_SMMU_SEC_SCR0_ADRS_OFFSET, USFCFG);

	/*Programming the MAIR0 register */
	AX_BASE_WRITE_REG32(base_address,
						AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_PRRR_MAIR0_ADRS_OFFSET, context_bank),
						MAIR_VALUE_LO);

	/*Programming the MAIR1 register */
	AX_BASE_WRITE_REG32(base_address,
						(AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_PRRR_MAIR0_ADRS_OFFSET, context_bank) + 4),
						MAIR_VALUE_HI);

	return AX_STATUS_SUCCESS;
}

/* This API configures the Transaltion Control register, refer include/ax3000/smmu/ax_smmu_api.h for details */
AX_STATUS ax_smmu_config_tcr(uint32_t base_address, uint32_t context_bank, uint32_t tcr_val,
							 uint32_t tcr2_val)
{
	if (!(IS_ALIGNED(base_address, __AX_ALIGN_SIZE))) {
		AX_LOG_DBG("Base address is not aligned, base = 0x%x\n", base_address);
		return AX_STATUS_INVALID_PARAMETER;
	}

	/* Check the context bank is valid or not */
	if (AX_MAX_NUM_CONTEXT_BANK <= context_bank) {
		AX_LOG_ERR("Invalid Context bank = %ld\n", context_bank);
		return AX_STATUS_OUT_OF_BOUNDS;
	}

	AX_BASE_WRITE_REG32(
		base_address, AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_TCR_LPAE_ADRS_OFFSET, context_bank), tcr_val);

	AX_BASE_WRITE_REG32(base_address,
						AX_SMMU_CB_REG_OFFSET_2(REG_SMMU_SEC_CB0_TCR2_ADRS_OFFSET, context_bank), tcr2_val);

	return AX_STATUS_SUCCESS;
}

/* This function initializes the SMMU unit for the stream, refer include/ax3000/smmu/ax_smmu_api.h for details */
AX_STATUS ax_smmu_init_stream(ax_smmu_t *smmu)
{
	uint32_t base_address = 0x0;
	uint32_t stream_id = 0x0;
	AX_STATUS status = AX_STATUS_FAILURE;

	/* Validate parameters*/
	if (NULL == smmu) {
		AX_LOG_ERR("Reference to SMMU data structure is NULL\n");
		return AX_STATUS_NULL_POINTER;
	}

	if (AX_SMMU_MAX_EN <= smmu->smmu_ip) {
		AX_LOG_ERR("Invalid SMMU IP block = %d\n", smmu->smmu_ip);
		return AX_STATUS_INVALID_PARAMETER;
	}

	/* Get base address */
	status = ax_smmu_ip_2_base_address(smmu->smmu_ip, &base_address);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could Not get base address, failed with status = 0x%lx\n", status);
		return status;
	}

	/* Get stream id */
	status = ax_smmu_ip_2_stream_id(smmu->smmu_ip, &stream_id);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could not get stream id, failed with status = 0x%lx\n", status);
		return status;
	}

	/* Clear fault status registers */
	status = ax_smmu_clear_global_fault_status(base_address);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could not clear global faults, failed with status = 0x%lx\n", status);
		return status;
	}

	/* Invalidate TLBs */
	status = ax_smmu_invalidate_tlb(base_address);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("TLB invalidation failed with status = 0x%lx\n", status);

		return status;
	}

	/* configure control register */
	status = ax_smmu_config_scr1(base_address);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("SCR register configuration failed with status = 0x%lx\n");
		return status;
	}

	/* Clear SMMU enable */
	status = ax_smmu_clear_enable(base_address, smmu->context_bank);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("MMU translation disable failed with status = 0x%lx\n", status);
		return status;
	}

	/* program stream id */
	status = ax_smmu_config_smr(base_address, smmu->context_bank, stream_id);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could not configure stream mapping register, failed with status = 0x%lx\n", status);
		return status;
	}

	/* Configure source to context register */
	status = ax_smmu_config_s2cr(base_address, smmu->context_bank);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could not map stream to context register, failed with status = 0x%lx\n", status);
		return status;
	}

	/* Set context bank attribute */
	status = ax_smmu_config_cb_attribute(base_address, smmu->context_bank, smmu->hypc);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could not set context bank attributes, failed with status = 0x%lx\n", status);
		return status;
	}

	/* Configure translation control register */
	status = ax_smmu_config_tcr(base_address, smmu->context_bank, smmu->tcr_val, smmu->tcr2_val);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could not set TCR, failed with status = 0x%lx\n", status);
		return status;
	}

	status = ax_smmu_config_ttbr(base_address, smmu->context_bank, smmu->ttbr0_high, smmu->ttbr0_low,
								 smmu->ttbr1_high, smmu->ttbr1_low);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could not set translation table base address, failed with status = 0x%lx\n", status);
		return status;
	}

	status = ax_smmu_config_scr0(base_address);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("Could not configure SCR0, failed with status = 0x%lx\n", status);
		return status;
	}

	/* Set SMMU enable */
	status = ax_smmu_set_enable(base_address, smmu->context_bank);
	if (AX_STATUS_SUCCESS != status) {
		AX_LOG_ERR("MMU translation enable failed with status = 0x%lx\n", status);
		return status;
	}

	AX_LOG_DBG("SMMU initialization completed\n");
	return AX_STATUS_SUCCESS;
}
