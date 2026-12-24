dd if=/dev/zero of=pad_8k.bin bs=1K count=8
cat pad_8k.bin u-boot.bin > u-boot_padded.bin
