FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    build-essential \
    cmake \
    curl \
    git \
    make \
    ninja-build \
    python3 \
    python3-pil \
    unzip \
    wget \
    && rm -rf /var/lib/apt/lists/*

RUN mkdir -p /opt/psn00bsdk

RUN cd /tmp && \
    wget -q https://github.com/Lameguy64/PSn00bSDK/releases/download/v0.24/PSn00bSDK-0.24-Linux.zip && \
    wget -q https://github.com/Lameguy64/PSn00bSDK/releases/download/v0.24/gcc-mipsel-none-elf-12.3.0-linux.zip && \
    unzip -q PSn00bSDK-0.24-Linux.zip -d /opt/psn00bsdk && \
    unzip -q gcc-mipsel-none-elf-12.3.0-linux.zip -d /opt/psn00bsdk && \
    rm PSn00bSDK-0.24-Linux.zip gcc-mipsel-none-elf-12.3.0-linux.zip

ENV PSN00BSDK=/opt/psn00bsdk/PSn00bSDK-0.24-Linux
ENV PATH="/opt/psn00bsdk/bin:/opt/psn00bsdk/PSn00bSDK-0.24-Linux/bin:${PATH}"

WORKDIR /project

CMD ["/bin/bash"]

