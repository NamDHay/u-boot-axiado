ccflags-$(CONFIG_CMD_AX_DIAG) += \
	$(addprefix -I,$(shell find $(srctree)/cmd/diag \( -name eip_linux -o -name eip_sample \) -prune -o -type d -print))

obj-$(CONFIG_CMD_AX_DIAG) += ax_diag.o
obj-$(CONFIG_CMD_AX_DIAG) += diag_common.o

obj-$(CONFIG_TARGET_SCM3005) += boards/diag_scm3005.o
obj-$(CONFIG_TARGET_ML) += boards/diag_ml.o
obj-$(CONFIG_TARGET_SCM3000) += boards/diag_scm3000.o
obj-$(CONFIG_TARGET_MK) += boards/diag_mk.o

obj-$(CONFIG_CMD_AX_DIAG) += hal/
obj-$(CONFIG_CMD_AX_DIAG) += lib_test/
