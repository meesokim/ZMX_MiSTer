ROOT_DIR := $(abspath .)
LOCAL_TOOLCHAIN := $(ROOT_DIR)/Main_MiSTer/gcc-arm-10.2-2020.11-x86_64-arm-none-linux-gnueabihf/bin
HOST_TOOLCHAIN := /home/msx/Main_MiSTer/gcc-arm-10.2-2020.11-x86_64-arm-none-linux-gnueabihf/bin
TOOLCHAIN_BIN ?= $(shell if [ -d "$(LOCAL_TOOLCHAIN)" ]; then echo "$(LOCAL_TOOLCHAIN)"; elif command -v arm-none-linux-gnueabihf-gcc >/dev/null 2>&1; then dirname "$$(command -v arm-none-linux-gnueabihf-gcc)"; elif [ -d "$(HOST_TOOLCHAIN)" ]; then echo "$(HOST_TOOLCHAIN)"; fi)
QUARTUS_SH ?= $(shell command -v quartus_sh 2>/dev/null)
MISTER_HOST ?= 192.168.0.134
MISTER_USER ?= root
RBF_DATE ?= $(shell date +%Y%m%d)
TOOLCHAIN_URL := https://developer.arm.com/-/media/Files/downloads/gnu-a/10.2-2020.11/binrel/gcc-arm-10.2-2020.11-x86_64-arm-none-linux-gnueabihf.tar.xz

.PHONY: all main zmxdrive fpga dist deploy clean submodules toolchain

all: main zmxdrive

submodules:
	git submodule update --init --recursive

toolchain:
	@if [ -d "$(LOCAL_TOOLCHAIN)" ]; then \
		echo "Toolchain already installed at $(LOCAL_TOOLCHAIN)"; \
	else \
		echo "Downloading ARM GCC 10.2-2020.11 into Main_MiSTer/..."; \
		wget -q --show-progress "$(TOOLCHAIN_URL)" -O /tmp/gcc-arm-10.2.tar.xz && \
		tar -xf /tmp/gcc-arm-10.2.tar.xz -C "$(ROOT_DIR)/Main_MiSTer" && \
		rm -f /tmp/gcc-arm-10.2.tar.xz; \
	fi

main:
	@if [ -z "$(TOOLCHAIN_BIN)" ]; then \
		echo "ERROR: arm-none-linux-gnueabihf-gcc not found. Run 'make toolchain' first."; \
		exit 1; \
	fi
	PATH="$(TOOLCHAIN_BIN):$$PATH" $(MAKE) -C Main_MiSTer -j$$(nproc)

zmxdrive:
	@if [ -z "$(TOOLCHAIN_BIN)" ]; then \
		echo "ERROR: arm-none-linux-gnueabihf-gcc not found. Run 'make toolchain' first."; \
		exit 1; \
	fi
	rm -f zmxdrive/mister/zmxdrive.o
	PATH="$(TOOLCHAIN_BIN):$$PATH" $(MAKE) -C zmxdrive TARGET_OS=MISTER MISTER_GCC="$(TOOLCHAIN_BIN)/arm-none-linux-gnueabihf"

fpga:
	@if [ -z "$(QUARTUS_SH)" ]; then \
		echo "ERROR: quartus_sh not found in PATH. Install Intel Quartus Prime Lite (17.0+) or set QUARTUS_SH."; \
		exit 1; \
	fi
	cd MSX_MiSTer && $(QUARTUS_SH) --flow compile MSX.qpf

dist: all
	mkdir -p dist/_Computer
	cp -f Main_MiSTer/bin/MiSTer dist/MiSTer
	cp -f zmxdrive/zmxdrive.zxm dist/zmxdrive.zxm
	@if [ -f MSX_MiSTer/output_files/MSX.rbf ]; then \
		cp -f MSX_MiSTer/output_files/MSX.rbf dist/_Computer/MSX_$(RBF_DATE).rbf; \
		echo "Packaged dist/_Computer/MSX_$(RBF_DATE).rbf"; \
	else \
		echo "Note: MSX_MiSTer/output_files/MSX.rbf not found (skipped FPGA RBF). Run 'make fpga' if needed."; \
	fi
	@ls -lh dist/ dist/_Computer/ 2>/dev/null || true

deploy:
	./deploy.sh $(MISTER_HOST)

clean:
	@if [ -n "$(TOOLCHAIN_BIN)" ]; then \
		PATH="$(TOOLCHAIN_BIN):$$PATH" $(MAKE) -C Main_MiSTer clean || true; \
	fi
	$(MAKE) -C zmxdrive clean TARGET_OS=MISTER || true
	rm -rf dist
