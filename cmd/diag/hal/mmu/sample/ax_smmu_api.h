/*
* Copyright (c) 2021-26 Axiado Corporation (or its affiliates). All rights reserved.
*/

#ifndef _AX_HAL_AX_SMMU_API_H
#define _AX_HAL_AX_SMMU_API_H

/**
 * @file ax_smmu_api.h
 * @brief This file defines the API that will be used for configuring SMMU block for a device/peripheral
 * 
 */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief This function clears the memory system fault status registers
 * 
 * @param base_address base address of the SMMU IP block
 * @param context_bank context bank index which will be used for accessing the required SMR register 
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_OUT_OF_BOUNDS when context bank number is invalid
 * @param AX_STATUS_SUCCESS when the faults status are cleared successfully
 */
AX_STATUS ax_smmu_clear_faults(uint32_t base_address, uint32_t context_bank);

/**
 * @brief This function clears the global fault status registers. Writing to the non-secure and 
 *        secure copies of the SMMU global fault register clears any previous global fault.
 * 
 * @param base_address base address of the SMMU IP block
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_SUCCESS when the faults status are cleared successfully
 */
AX_STATUS ax_smmu_clear_global_fault_status(uint32_t base_address);

/**
 * @brief This function invalidates the translation lookup buffer entries.
 *        TLB entries from a prior use of the translation scheme might still be present and 
 *        are in use by the context bank. Those stale entries must be removed
 * 
 * @param base_address base address of the SMMU IP block
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_SUCCESS when the translation lookup buffers are cleared successfully
 */
AX_STATUS ax_smmu_invalidate_tlb(uint32_t base_address);

/**
 * @brief This function enables the MMU translation behaviour for the SMMU block 
 * 
 * @param base_address base address of the SMMU IP block
 * @param context_bank context bank index which will be used for accessing the required SMR register 
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_OUT_OF_BOUNDS when context bank number is invalid
 * @param AX_STATUS_SUCCESS when the MMU translation is enabled successfully
 */
AX_STATUS ax_smmu_set_enable(uint32_t base_address, uint32_t context_bank);

/**
 * @brief This function disables the MMU translation behaviour for the SMMU block 
 * 
 * @param base_address base address of the SMMU IP block
 * @param context_bank context bank index which will be used for accessing the required SMR register 
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_OUT_OF_BOUNDS when context bank number is invalid
 * @param AX_STATUS_SUCCESS when the MMU translation is disabled successfully
 */
AX_STATUS ax_smmu_clear_enable(uint32_t base_address, uint32_t context_bank);

/**
 * @brief This API configures the attribute for a translation context bank. If the S2CRn specifies 
 *        the initial context for a transaction is a translation context bank, then CBARn needs to 
 *        be configured for specifying the attributes for the context bank
 * 
 * @param base_address base address of the SMMU IP block
 * @param context_bank context bank index which will be used for accessing the required S2CRn register 
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_OUT_OF_BOUNDS when context bank number is invalid
 * @param AX_STATUS_SUCCESS when the context bank attributes are configured successfully
 */
AX_STATUS ax_smmu_config_cb_attribute(uint32_t base_address, uint32_t context_bank, bool hypc);

/**
 * @brief This API configures Translation Table Base Registers (SMMU_CBn_TTBRm). 
 *        SMMU_CBn_TTBR0 and SMMU_CBn_TTBR1 holds the base address of translation table 0 
 *        and translation table 1 respectively.
 * 
 * @param base_address base address of the SMMU IP block
 * @param context_bank context bank index which will be used for accessing the required TTBRn register 
 * @param ttbr0_high Translation Table Base Registers 0 value (upper 32 bits)
 * @param ttbr0_low  Translation Table Base Registers 0 value (lower 32 bits)
 * @param ttbr1_high Translation Table Base Registers 1 value (upper 32 bits)
 * @param ttbr1_low Translation Table Base Registers 1 value (lower 32 bits)
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE)
 * @param AX_STATUS_OUT_OF_BOUNDS when context bank number is invalid 
 * @param AX_STATUS_SUCCESS when the context bank attributes are configured successfully
 */
AX_STATUS ax_smmu_config_ttbr(uint32_t base_address, uint32_t context_bank, uint32_t ttbr0_high,
							  uint32_t ttbr0_low, uint32_t ttbr1_high, uint32_t ttbr1_low);

/**
 * @brief This API configures Translation Control Registers (SMMU_CBn_TCR, SMMU_CBn_TCR2). 
 *        TCR helps in determining translation properties, including which of the 
 *        Translation Table Base Registers, SMMU_CBn_TTBRm, defines the base address for 
 *        the translation table walk required when an input address is not found in the TLB.
 * 
 * @param base_address base address of the SMMU IP block
 * @param context_bank context bank index which will be used for accessing the required TCR register 
 * @param tcr_val Translation Control Register val
 * @param tcr2_val Translation Control Register 2 val
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE)
 * @param AX_STATUS_OUT_OF_BOUNDS when context bank number is invalid
 * @param AX_STATUS_SUCCESS when the context bank attributes are configured successfully
 */
AX_STATUS ax_smmu_config_tcr(uint32_t base_address, uint32_t context_bank, uint32_t tcr_val,
							 uint32_t tcr2_val);

/**
 * @brief This function initializes the SMMU for the IP block. Function uses the passed in parameters 
 *        to configure the SMMU with the required parameters by following the initialization sequence.
 *		  It performs several configuration steps, such as clearing fault status registers,
 * 		  invalidating TLBs, configuring control registers, setting context bank attributes,
 * 		  and enabling MMU translation.
 * 
 * @param smmu reference to the SMMU data structure containing the required parameter for initializing SMMU
 * @return AX_STATUS returns the status of operation (success or failure)
 * 
 * @param AX_STATUS_NULL_POINTER when the reference to SMMU data is NULL
 * @param AX_STATUS_INVALID_PARAMETER when base address is not aligned (__AX_ALIGN_SIZE) 
 * @param AX_STATUS_SUCCESS when the SMMU for the stream has been initialized successfully
 */
AX_STATUS ax_smmu_init_stream(ax_smmu_t *smmu);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _AX_HAL_AX_SMMU_API_H */
