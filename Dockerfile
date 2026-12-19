FROM emscripten/emsdk:7.0.5

# Ubuntu 24.04 marks its Python installation as externally managed.
RUN pip3 install --break-system-packages meson ninja

WORKDIR /gcc-arm
ARG TARGETARCH
RUN if [ "$TARGETARCH" = "amd64" ]; \
    then export TOOLCHAIN_ARCH="x86_64"; \
    else export TOOLCHAIN_ARCH="aarch64"; \
    fi; \
    wget https://developer.arm.com/-/media/Files/downloads/gnu-rm/10-2020q4/gcc-arm-none-eabi-10-2020-q4-major-$TOOLCHAIN_ARCH-linux.tar.bz2; \
    tar -xf gcc-arm-none-eabi-10-2020-q4-major-$TOOLCHAIN_ARCH-linux.tar.bz2;

ENV GCC_PATH=/gcc-arm/gcc-arm-none-eabi-10-2020-q4-major/bin
RUN export PATH=$GCC_PATH:$PATH
RUN echo $GCC_PATH

WORKDIR /signaletic
