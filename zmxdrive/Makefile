TARGET=zmxdrive
TARGET_OS ?= MISTER
.DEFAULT_GOAL := all

EXAMPLE=example
MPG123_DEP=
MPG123_SRC_DIR=mpg123
WIN_RUNTIME_DEP=
MINGW_THREAD_MODEL ?= win32
OPTFLAGS ?= -O2

ifeq ($(TARGET_OS),windows)
	ifeq ($(MINGW_THREAD_MODEL),win32)
		CC=x86_64-w64-mingw32-gcc-win32
		CXX=x86_64-w64-mingw32-g++-win32
	else
		CC=x86_64-w64-mingw32-gcc
		CXX=x86_64-w64-mingw32-g++
	endif
	TOOLCHAIN=x86_64-w64-mingw32
	USE_STATIC_MPG123 ?= 1
	MPG123_WIN_SRC_DIR ?= $(abspath mpg123)
	MPG123_WIN_BUILD_DIR ?= build/mpg123-win
	MPG123_WIN_PREFIX ?= $(abspath $(MPG123_WIN_BUILD_DIR))/install
	MPG123_WIN_STATIC_LIB ?= $(MPG123_WIN_PREFIX)/lib/libmpg123.a
	ZEMMIX_EXT=zxw
	LIBINFO=
	FLAGS = -DWIN32 -D_WINDOWS
	ifeq ($(USE_STATIC_MPG123),1)
		MPG123_DEP=$(MPG123_WIN_STATIC_LIB)
		MPG123_CFLAGS=-I$(MPG123_WIN_PREFIX)/include
		MPG123_LIBS=$(MPG123_WIN_STATIC_LIB)
	endif
	# 라이브러리 경로와 이름을 명시적으로 지정
	# MINLZLIB_PATH = ./win64/libminlzlib.a
	LDFLAGS=-static-libgcc -static-libstdc++ -lole32 -lwinmm $(MINLZLIB_PATH) liblhasa-win.a
	LDFLAGS += $(MPG123_LIBS) -lshlwapi
	ifeq ($(MINGW_THREAD_MODEL),posix)
		LDFLAGS += -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
		WINPTHREAD_DLL := $(shell $(CC) -print-file-name=libwinpthread-1.dll)
		WIN_RUNTIME_DEP=libwinpthread-1.dll
	endif
	FLAGS += $(MPG123_CFLAGS)
	CXXFLAGS = -fpermissive -DWIN32 -D_WINDOWS
	CXXFLAGS += $(MPG123_CFLAGS)
	ODIR = win64
else ifeq ($(TARGET_OS),RASPPI)
	RASPPI=-DRASPPI=1 -DVFS=1
	STARTUP=
	TOOLCHAIN=arm-none-eabi
	CC=$(TOOLCHAIN)-gcc
	CXX=$(TOOLCHAIN)-g++
	ARCH_FLAGS = -mcpu=arm1176jzf-s -marm -mfpu=vfp -mfloat-abi=hard
	FLAGS += $(ARCH_FLAGS) -DNO_THREAD
	CXXFLAGS = -fpermissive $(ARCH_FLAGS)
	CFLAGS += $(ARCH_FLAGS)
	ZEMMIX_EXT=zxb
	EXAMPLE=
	LDFLAGS = $(ARCH_FLAGS) -shared -fPIC liblhasa_arm.a
	OBJCOPY := $(TOOLCHAIN)-objcopy
	OBJDUMP := $(TOOLCHAIN)-objdump
	ODIR = raspian
else ifeq ($(TARGET_OS),MISTER)
	MISTER_GCC ?= $(shell if [ -x "../Main_MiSTer/gcc-arm-10.2-2020.11-x86_64-arm-none-linux-gnueabihf/bin/arm-none-linux-gnueabihf-gcc" ]; then echo "$(abspath ../Main_MiSTer/gcc-arm-10.2-2020.11-x86_64-arm-none-linux-gnueabihf/bin/arm-none-linux-gnueabihf)"; elif command -v arm-none-linux-gnueabihf-gcc >/dev/null 2>&1; then echo "arm-none-linux-gnueabihf"; elif [ -x "/home/msx/Main_MiSTer/gcc-arm-10.2-2020.11-x86_64-arm-none-linux-gnueabihf/bin/arm-none-linux-gnueabihf-gcc" ]; then echo "/home/msx/Main_MiSTer/gcc-arm-10.2-2020.11-x86_64-arm-none-linux-gnueabihf/bin/arm-none-linux-gnueabihf"; else echo "arm-none-linux-gnueabihf"; fi)
	CC=$(MISTER_GCC)-gcc
	CXX=$(MISTER_GCC)-g++
	AR=$(MISTER_GCC)-ar
	RANLIB=$(MISTER_GCC)-ranlib
	STRIP=$(MISTER_GCC)-strip
	ARCH_FLAGS = -march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=hard
	FLAGS = $(ARCH_FLAGS) -DMISTER=1 -fpermissive -fPIC -std=gnu++17
	CXXFLAGS = $(ARCH_FLAGS) -DMISTER=1 -fpermissive -fPIC -std=gnu++17
	CFLAGS = $(ARCH_FLAGS) -DMISTER=1 -fPIC
	ZEMMIX_EXT=zxm
	LIBINFO=
	EXAMPLE=
	TOOLCHAIN=.
	LDFLAGS = $(ARCH_FLAGS) -shared -fPIC -lpthread -ldl liblhasa_arm.a
	ODIR = mister
else 
	CC=gcc
	CXX=g++
	TOOLCHAIN=.
	ZEMMIX_EXT=zxl
	LIBINFO=libinfo
	FLAGS = -fpermissive
	MPG123_SRC_DIR ?= /usr/local/src/mpg123
	ifeq ($(wildcard $(MPG123_SRC_DIR)),)
		USE_STATIC_MPG123 ?= 0
	else
		USE_STATIC_MPG123 ?= 1
	endif
	MPG123_BUILD_DIR ?= build/mpg123
	MPG123_PREFIX ?= $(abspath $(MPG123_BUILD_DIR))/install
	MPG123_STATIC_LIB ?= $(MPG123_PREFIX)/lib/libmpg123.a
	MPG123_INCLUDE_DIR ?= $(MPG123_PREFIX)/include
	SDL2_CFLAGS=$(shell pkg-config --cflags sdl2 2>/dev/null)
	SDL2_LIBS=$(shell pkg-config --libs sdl2 2>/dev/null)
	ifeq ($(USE_STATIC_MPG123),1)
		MPG123_DEP=$(MPG123_STATIC_LIB)
		MPG123_CFLAGS=-I$(MPG123_INCLUDE_DIR)
		MPG123_LIBS=-Wl,-Bstatic $(MPG123_STATIC_LIB) -Wl,-Bdynamic
	else
		MPG123_CFLAGS=$(shell pkg-config --cflags libmpg123 2>/dev/null || pkg-config --cflags mpg123 2>/dev/null)
		MPG123_LIBS=$(shell pkg-config --libs libmpg123 2>/dev/null || pkg-config --libs mpg123 2>/dev/null)
	endif
	LDFLAGS=-ldl $(TOOLCHAIN)/liblhasa.a
	LDFLAGS += $(SDL2_LIBS) $(MPG123_LIBS)
	FLAGS += $(SDL2_CFLAGS) $(MPG123_CFLAGS)
	CXXFLAGS += $(SDL2_CFLAGS) $(MPG123_CFLAGS)
	ODIR = linux
endif
FLAGS += -DMINIZ_NO_TIME -fPIC -Iinclude -Ibaserom -Idiskrom -Idsk2rom -Iminiz -I. $(RASPPI)
CXXFLAGS += -DMINIZ_NO_TIME -fPIC -Iinclude -Ibaserom -Idiskrom -Idsk2rom -Iminiz -I. $(RASPPI)
FLAGS += $(OPTFLAGS)
CXXFLAGS += $(OPTFLAGS)

# build directory per architecture to avoid object mix
OBJDIR := $(ODIR)
# ensure directory exists when building
$(shell mkdir -p $(OBJDIR))

# source files and automatic dependency generation
SOURCES = $(shell find -maxdepth 1 -name "*.c" -o -name "*.cpp" -o -name "*.cc")
SOURCES += $(shell find miniz -name "*.c")

# object files (relative names)
COBJS := $(shell echo $(SOURCES) | sed -r 's/\.s|\.c|\.cpp|.cc/\.o/g')
# prefix with OBJDIR
COBJS := $(patsubst %,$(OBJDIR)/%,$(COBJS))

# final object list contains main target object as well
OBJS := $(COBJS)

EXCLUDE_SRCS = example.cc libinfo.cc zmxdump.cc main.cc zmx.cc

SOURCES := $(filter-out $(EXCLUDE_SRCS), $(SOURCES))
OBJS := $(filter-out $(patsubst %,$(OBJDIR)/%,$(EXCLUDE_SRCS:.cc=.o)) $(patsubst %,$(OBJDIR)/./%,$(EXCLUDE_SRCS:.cc=.o)), $(OBJS))

# compiler flags for dependency files
DEPFLAGS = -MMD -MP
CFLAGS += -DMINIZ_NO_TIME -Iinclude -Ibaserom -Idiskrom $(RASPPI) -fPIC $(DEPFLAGS)
CFLAGS += $(OPTFLAGS)
CXXFLAGS += $(DEPFLAGS)

DEBUGFLAGS = $(OPTFLAGS) -D _DEBUG -shared -fPIC
RELEASEFLAGS = -O2 -D DEBUG -combine -fwhole-program -shared -L../lib -L$(TOOLCHAIN)
LDFLAGS += -L../lib -L$(TOOLCHAIN)

# include dependency files for header changes
DEPS := $(OBJS:.o=.d)
-include $(DEPS)

$(OBJDIR)/%.o: %.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

all: baserom $(TARGET).$(ZEMMIX_EXT)

ifeq ($(TARGET_OS),)
all: $(EXAMPLE) $(LIBINFO) zmxdump
endif

ifeq ($(TARGET_OS),MISTER)
all: $(TARGET).$(ZEMMIX_EXT) lib$(TARGET).a
endif

# ensure baserom is built by running make in its directory
.PHONY: baserom
baserom:
	$(MAKE) -C baserom all || true

lib$(TARGET).a: $(OBJS)
	$(AR) rcs $@ $(OBJS)
	$(RANLIB) $@

$(TARGET).$(ZEMMIX_EXT): $(OBJS) $(MPG123_DEP) baserom | $(WIN_RUNTIME_DEP)
	$(CXX) $(FLAGS) $(CFLAGS) $(DEBUGFLAGS) -o $(TARGET).$(ZEMMIX_EXT) $(OBJS) $(LDFLAGS) 
ifeq ($(TARGET_OS),RASPPI)
	$(TOOLCHAIN)-strip --strip-unneeded $(TARGET).$(ZEMMIX_EXT)
endif 
ifeq ($(TARGET_OS),MISTER)
	$(STRIP) --strip-unneeded $(TARGET).$(ZEMMIX_EXT)
endif 

example: $(OBJDIR)/example.o $(OBJDIR)/zmx.o
	$(CXX) $(FLAGS) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

zmxdump: $(OBJDIR)/zmxdump.o $(OBJDIR)/zmx.o
	$(CXX) $(FLAGS) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

libinfo: $(OBJDIR)/libinfo.o
	$(CXX) $(FLAGS) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

zmx_runner: zmx_runner.cc
	$(CXX) $(CXXFLAGS) -o $@ $< -ldl

clean:
	$(RM) $(TARGET).$(ZEMMIX_EXT) libinfo example zmx_runner zmxdump
	$(RM) -rf $(OBJDIR)

ifeq ($(TARGET_OS),windows)
ifeq ($(USE_STATIC_MPG123),1)

ifeq ($(MINGW_THREAD_MODEL),posix)
libwinpthread-1.dll:
	@cp -f "$(WINPTHREAD_DLL)" $@
endif

$(MPG123_WIN_STATIC_LIB):
	@if [ ! -d "$(MPG123_WIN_SRC_DIR)" ]; then \
		echo "ERROR: mpg123 source not found at $(MPG123_WIN_SRC_DIR)"; \
		echo "       set MPG123_WIN_SRC_DIR=/path/to/mpg123 and re-run make"; \
		exit 1; \
	fi
	@if [ ! -x "$(MPG123_WIN_SRC_DIR)/configure" ]; then \
		echo "ERROR: configure script not found in $(MPG123_WIN_SRC_DIR)"; \
		echo "       run autogen.sh in mpg123 source first"; \
		exit 1; \
	fi
	@if [ -f "$(MPG123_WIN_SRC_DIR)/config.status" ]; then \
		$(MAKE) -C "$(MPG123_WIN_SRC_DIR)" distclean || true; \
	fi
	@rm -rf "$(MPG123_WIN_BUILD_DIR)"
	@mkdir -p "$(MPG123_WIN_BUILD_DIR)"
	@cd "$(MPG123_WIN_BUILD_DIR)" && "$(abspath $(MPG123_WIN_SRC_DIR))/configure" \
		--host=x86_64-w64-mingw32 \
		--disable-components --enable-libmpg123 \
		--disable-modules --with-audio=dummy \
		--disable-shared --enable-static --with-pic \
		--prefix="$(MPG123_WIN_PREFIX)" \
		CC="$(CC)" AR="$(TOOLCHAIN)-ar" RANLIB="$(TOOLCHAIN)-ranlib"
	@$(MAKE) -C "$(MPG123_WIN_BUILD_DIR)"
	@$(MAKE) -C "$(MPG123_WIN_BUILD_DIR)" install

.PHONY: mpg123-static-win
mpg123-static-win: $(MPG123_WIN_STATIC_LIB)

endif
endif

ifneq ($(TARGET_OS),windows)
ifneq ($(TARGET_OS),RASPPI)
ifeq ($(USE_STATIC_MPG123),1)

$(MPG123_STATIC_LIB):
	@if [ ! -d "$(MPG123_SRC_DIR)" ]; then \
		echo "ERROR: mpg123 source not found at $(MPG123_SRC_DIR)"; \
		echo "       set MPG123_SRC_DIR=/path/to/mpg123 and re-run make"; \
		exit 1; \
	fi
	@if [ ! -x "$(MPG123_SRC_DIR)/configure" ]; then \
		echo "ERROR: configure script not found in $(MPG123_SRC_DIR)"; \
		echo "       run autogen.sh in mpg123 source first"; \
		exit 1; \
	fi
	@mkdir -p "$(MPG123_BUILD_DIR)"
	@cd "$(MPG123_BUILD_DIR)" && "$(abspath $(MPG123_SRC_DIR))/configure" --disable-shared --enable-static --with-pic --prefix="$(MPG123_PREFIX)"
	@$(MAKE) -C "$(MPG123_BUILD_DIR)"
	@$(MAKE) -C "$(MPG123_BUILD_DIR)" install

.PHONY: mpg123-static
mpg123-static: $(MPG123_STATIC_LIB)

endif
endif
endif
