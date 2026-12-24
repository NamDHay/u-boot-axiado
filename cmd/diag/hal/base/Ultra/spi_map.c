// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra SPI instances (data only). IRQ numbers: Kirkwood_Interrupts_revB.md, "A53 GIC" sheet. No SPI4
 */

#include "ax_diag.h"
#include "ax_spi.h"
#include "dwc_spi.h"

AX_SPI_DESC(0, AX3000_CSR_BASE_ADRS_SPI_0, 147, "SPI0", 400000000, &dwc_spi_driver);
AX_SPI_DESC(1, AX3000_CSR_BASE_ADRS_SPI_1, 148, "SPI1", 400000000, &dwc_spi_driver);
AX_SPI_DESC(2, AX3000_CSR_BASE_ADRS_SPI_2, 149, "SPI2", 400000000, &dwc_spi_driver);
AX_SPI_DESC(3, AX3000_CSR_BASE_ADRS_SPI_3, 150, "SPI3", 400000000, &dwc_spi_driver);
AX_SPI_DESC(5, AX3000_CSR_BASE_ADRS_SPI_5, 151, "SPI5", 400000000, &dwc_spi_driver);
AX_SPI_DESC(6, AX3000_CSR_BASE_ADRS_SPI_6, 152, "SPI6", 400000000, &dwc_spi_driver);
