FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
ENV DDS_VERSION=11.0.1

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        ca-certificates \
        cmake \
        g++-14 \
        gcc-14 \
        git \
        ninja-build \
        pkg-config \
        python3 \
        python3-pip \
        python3-venv \
    && update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-14 140 \
    && update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-14 140 \
    && update-alternatives --install /usr/bin/cc cc /usr/bin/gcc-14 140 \
    && update-alternatives --install /usr/bin/c++ c++ /usr/bin/g++-14 140 \
    && rm -rf /var/lib/apt/lists/*

RUN cd /tmp \
    && git clone --depth 1 --branch $DDS_VERSION  https://github.com/eclipse-cyclonedds/cyclonedds.git \
    && cd cyclonedds \
    && mkdir build \
    && cd build \
    && cmake -DCMAKE_INSTALL_PREFIX=/usr/local .. \
    && cmake --build . \
    && cmake --build . --target install

WORKDIR /workspaces/dds
