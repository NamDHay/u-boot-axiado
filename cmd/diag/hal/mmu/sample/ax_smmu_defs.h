/*
 * Copyright (c) 2021-26 Axiado Corporation (or its affiliates). All rights reserved.
 */
#ifndef _AX_HAL_AX_SMMU_DEFS_H
#define _AX_HAL_AX_SMMU_DEFS_H

/**
 * @file ax_smmu_api.h
 * @brief defines the data types and other definitions required for the configuration of SMMU block
 * 
 */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* List of SMMU IP block */
#define AX_SMMU_DISP_EN		0 /**< Display SMMU IP block */
#define AX_SMMU_DMA_EN		1 /**< DMA SMMU IP block */
#define AX_SMMU_FWL_EN		2 /**< M55 Firewall SMMU IP block */
#define AX_SMMU_HCP_EN		3 /**< HCP SMMU IP block */
#define AX_SMMU_ML0_M55_EN	4 /**< ML0 M55 SMMU IP block */
#define AX_SMMU_ML1_M55_EN	5 /**< ML1 M55 SMMU IP block */
#define AX_SMMU_ML2_M55_EN	6 /**< ML2 M55 SMMU IP block */
#define AX_SMMU_ML3_M55_EN	7 /**< ML3 M55 SMMU IP block */
#define AX_SMMU_PCIEX1_EN	8 /**< PCI 1 SMMU IP block */
#define AX_SMMU_PCIEX2_EN	9 /**< PCI 2 SMMU IP block */
#define AX_SMMU_EMMC_EN		10 /**< EMMC SMMU IP block */
#define AX_SMMU_USB3_0_EN	11 /**< USB3 0th SMMU IP block */
#define AX_SMMU_USB3_1_EN	12 /**< USB3 1st SMMU IP block */
#define AX_SMMU_USB2_0_EN	13 /**< USB2 0th SMMU IP block */
#define AX_SMMU_USB2_1_EN	14 /**< USB2 1st SMMU IP block */
#define AX_SMMU_USB2_2_EN	15 /**< USB2 2nd SMMU IP block */
#define AX_SMMU_USB2_3_EN	16 /**< USB2 3rd SMMU IP block */
#define AX_SMMU_GPU_EN		17 /**< GPU SMMU IP block */
#define AX_SMMU_FWL_M55_EN	18 /**< Firewall M55 SMMU IP block */
#define AX_SMMU_ML0_NPU0_EN 19 /**< ML0 Neural Processing Unit SMMU IP block */
#define AX_SMMU_ML1_NPU0_EN 20 /**< ML1 Neural Processing Unit SMMU IP block */
#define AX_SMMU_ML2_NPU0_EN 21 /**< ML2 Neural Processing Unit SMMU IP block */
#define AX_SMMU_ML3_NPU0_EN 22 /**< ML3 Neural Processing Unit SMMU IP block */
#define AX_SMMU_ML0_NPU1_EN 23 /**< ML0 Neural Processing Unit SMMU IP block */
#define AX_SMMU_ML1_NPU1_EN 24 /**< ML1 Neural Processing Unit SMMU IP block */
#define AX_SMMU_ML2_NPU1_EN 25 /**< ML2 Neural Processing Unit SMMU IP block */
#define AX_SMMU_ML3_NPU1_EN 26 /**< ML3 Neural Processing Unit SMMU IP block */
#define AX_SMMU_SDIO_EN		27 /**< SDIO SMMU IP block */

#define AX_SMMU_R52_EN 28 /**< R52 enable - Ultra only */
#define AX_SMMU_MAX_EN 29 /**< Maximum number of SMMU IP block */

/** SMMU StreamID valid bit */
#define STREAM_VALID BIT(31)

/** StreamID bits irrelevant to the Stream ID */
#define STREAM_BIT_MASK (BIT(30) | BIT(29) | BIT(28) | BIT(27) | BIT(26))

/* List of Stream ID for SMMU */
#define AX_SMMU_STREAM_ID_0_VAL (STREAM_VALID | STREAM_BIT_MASK | 0x0) /**< Stream ID 0 value */
#define AX_SMMU_STREAM_ID_1_VAL (STREAM_VALID | STREAM_BIT_MASK | 0x1) /**< Stream ID 1 value */
#define AX_SMMU_STREAM_ID_2_VAL (STREAM_VALID | STREAM_BIT_MASK | 0x2) /**< Stream ID 2 value */
#define AX_SMMU_STREAM_ID_3_VAL (STREAM_VALID | STREAM_BIT_MASK | 0x3) /**< Stream ID 3 value */
#define AX_SMMU_STREAM_ID_4_VAL (STREAM_VALID | STREAM_BIT_MASK | 0x4) /**< Stream ID 4 value */
#define AX_SMMU_STREAM_ID_5_VAL (STREAM_VALID | STREAM_BIT_MASK | 0x5) /**< Stream ID 5 value */
#define AX_SMMU_STREAM_ID_6_VAL (STREAM_VALID | STREAM_BIT_MASK | 0x6) /**< Stream ID 6 value */
#define AX_SMMU_STREAM_ID_7_VAL (STREAM_VALID | STREAM_BIT_MASK | 0x7) /**< Stream ID 7 value */

/* Context Bank Definition */
#define AX_CONTEXT_BANK_0		0x00 /**< SMMU Context Bank 0 */
#define AX_CONTEXT_BANK_1		0x01 /**< SMMU Context Bank 1 */
#define AX_CONTEXT_BANK_2		0x02 /**< SMMU Context Bank 2 */
#define AX_CONTEXT_BANK_3		0x03 /**< SMMU Context Bank 3 */
#define AX_CONTEXT_BANK_4		0x04 /**< SMMU Context Bank 4 */
#define AX_CONTEXT_BANK_5		0x05 /**< SMMU Context Bank 5 */
#define AX_CONTEXT_BANK_6		0x06 /**< SMMU Context Bank 6 */
#define AX_CONTEXT_BANK_7		0x07 /**< SMMU Context Bank 7 */
#define AX_MAX_NUM_CONTEXT_BANK 0x08 /**< Maximum number of context bank in SMMU */

/** Mask value which be used during SMMU SCR1 register configuration */
#define AX_SMMU_SCR1_MASK 0xFFFF0000

/** SMMU Register offset based on the context bank */
#define AX_SMMU_CB_REG_OFFSET(base, cb)	  (base + (cb * 4))
#define AX_SMMU_CB_REG_OFFSET_2(base, cb) (base + (cb * 0x1000))

/* SMMU Configuration Register 0 bit definitions */
#define USFCFG	 BIT(10) /**< Unidentified stream fault configuration bit */
#define CLIENTPD BIT(0) /**< Client Port Disable bit*/

/* SMMU System Control Register bit definitions */
#define HUPCF BIT(8) /**< Hit under previous context fault bit*/

/* SMMU S2CR bit definitions */
/** Read Allocate Configuration, controls the allocation hint for read accesses. */
#define RACFG (BIT(21) | BIT(20))

/** Write Allocation Configuration, controls the allocation hint for write accesses */
#define WACFG (BIT(23) | BIT(22))

/** Transient Allocate Configuration, controls the transient allocation hint */
#define TRANSIENTCFG BIT(29)

/** ARM recommended value for S2CR */
#define S2CR_PRESET (TRANSIENTCFG | WACFG | RACFG)

/* Context bank attribute register bit definitions */
/** Stage 2 translation */
#define TRANSLATION_CONTEXT_TYPE0 0x00

/** Stage 1 with stage 2 bypass mode */
#define TRANSLATION_CONTEXT_TYPE1 BIT(16)

/** Stage 1 context with stage 2 fault */
#define TRANSLATION_CONTEXT_TYPE2 BIT(17)

/** Stage 1 followed by stage 2 translation context.*/
#define TRANSLATION_CONTEXT_TYPE3 (BIT(17) | BIT(16))

/** Hypervisor Context (HYPC) enable bit*/
#define HYPMODE BIT(10)

/* Context bank 2 attribute register bit definitions */
#define VA64 BIT(0) /**< Virtual address width bit */

/** Mask for clearing the fault registers */
#define CLEAR_ALL_FAULT 0xFFFFFFFF

/** Macro value used for MAIR high value */
#define MAIR_VALUE_HI 0xFFFFFFFF

/** Macro value used for MAIR low value */
#define MAIR_VALUE_LO 0xFFFFFFFF

/** Macro value used for offset increment by 4 */
#define OFFSET_INCREMENT 0x4

/* Translation Control Register bit definitions */
/** Physical Address Size 32bits, 4GB */
#define PASIZE_32BITS 0x0

/** Physical Address Size 36bits, 64GB */
#define PASIZE_36BITS BIT(0)

/** Physical Address Size 40bits, 1TB */
#define PASIZE_40BITS BIT(1)

/** Physical Address Size 42bits, 4TB */
#define PASIZE_42BITS (BIT(0) | BIT(1))

/** Physical Address Size 44bits, 16TB */
#define PASIZE_44BITS BIT(2)

/** Physical Address Size 48bits, 256TB */
#define PASIZE_48BITS (BIT(0) | BIT(2))

#define TG0_4KB		 0x0 /**< 4KB granule size */
#define TG0_64KB	 BIT(14) /**< 64KB granule size */
#define TG0_16KB	 BIT(15) /**< 16KB granule size */
#define TG0_RESERVED (BIT(15) | BIT(14)) /**< Reserved */

/* Sign Extension Position */
/** bit position 31 for sign-extending the stage 1 input address */
#define SEP_BIT31 0x0

/** bit position 35 for sign-extending the stage 1 input address */
#define SEP_BIT35 BIT(15)

/** bit position 39 for sign-extending the stage 1 input address */
#define SEP_BIT39 BIT(16)

/** bit position 41 for sign-extending the stage 1 input address */
#define SEP_BIT41 (BIT(16) | BIT(15))

/** bit position 43 for sign-extending the stage 1 input address */
#define SEP_BIT43 BIT(17)

/** bit position 47 for sign-extending the stage 1 input address */
#define SEP_BIT47 (BIT(17) | BIT(15))

#define SEP_NOT_PERFORMED (BIT(15) | BIT(16) | BIT(17)) /* Sign-extending not performed*/

#define TBI0 BIT(5) /*Top Byte Ignored 0*/

#define TBI1 BIT(6) /*Top Byte Ignored 1*/

/*Top Byte Ignored. Indicates whether the top byte of the
 input address can be used for address match for the TTBR region*/
#define TBI (TBI0 | TBI1)

/*Extended Address Enable.
The possible values of this bit are:
 	0 Use the translation system defined in the AArch32 Short-descriptor.
 	1 Use the translation system defined in the AArch32 Long-descriptor.*/
#define EXTENDED_ADDRESS_EMABLED (BIT(31))

/*Translation table walk disable for translations using TTBR1. 
This bit controls whether a translation table walk is performed on a TLB miss, 
for an address that is translated using TTBR1.The encoding of this bit is:
	0 Perform translation table walks using TTBR1.
	1 A TLB miss on an address that is translat*/
#define TABLE_WALK_NOT_PERFORMED (BIT(5))

/* Context bank System Control Register bit definitions */
#define MMU_ENABLE					BIT(0) /**< MMU Enable bit (M) in CBnSCR */
#define BIG_ENDIAN_FORMAT_TTE		BIT(4) /**< Translation table entries format bit (E) in CBnSCR */
#define CONTEXT_FAULT_REPORT_ENABLE BIT(5) /**< CFRE bit in CBnSCR */
#define CONTEXT_INTERRUPT_ENABLE	BIT(6) /**< CFIE bit in CBnSCR */

/**
 * @brief Structure that defines the parameters required for the initialization of SMMU for an IP block 
 * 
 */
typedef struct ax_smmu {
	/**
	 * @brief SMMU IP block which will be initialized for address translation
	 * 
	 */
	uint32_t smmu_ip;
	/**
	 * @brief Context bank index which will be used for address translation
	 * 
	 */
	uint32_t context_bank;
	/**
	 * @brief Translation control register value which allows configuration for stage 2 translations
	 * 
	 */
	uint32_t tcr_val;
	/**
	 * @brief Translation control register 2 value which extends the TCR by adding 
	 * additional control information about the translation granule size and 
	 * the size of the intermediate physical address
	 * 
	 */
	uint32_t tcr2_val;
	/**
	 * @brief Holds base address of translation table 0 (lower 32 bits)
	 * 
	 */
	uint32_t ttbr0_low;
	/**
	 * @brief Holds base address of translation table 0 (upper 32 bits)
	 * 
	 */
	uint32_t ttbr0_high;
	/**
	 * @brief holds the base address of translation table 1 (lower 32 bits)
	 * 
	 */
	uint32_t ttbr1_low;
	/**
	 * @brief holds the base address of translation table 1 (upper 32 bits)
	 * 
	 */
	uint32_t ttbr1_high;
	/**
	 * @brief Hypervisor Context (HYPC) enable
	 * 
	 */
	bool hypc;
} __AX_PACKED ax_smmu_t;

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* _AX_HAL_AX_SMMU_DEFS_H */
