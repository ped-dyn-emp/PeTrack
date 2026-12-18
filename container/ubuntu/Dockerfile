FROM ubuntu:26.04

ARG DEBIAN_FRONTEND=noninteractive

# Update the repositories
RUN apt-get update && apt-get -y install ca-certificates tzdata locales && \
    locale-gen en_US.UTF-8

ENV LANG=en_US.UTF-8
ENV LANGUAGE=en_US:en
ENV LC_ALL=en_US.UTF-8

# Install the needed tools
RUN echo "deb [trusted=yes] http://apt.llvm.org/plucky/ llvm-toolchain-plucky-21 main" | tee /etc/apt/sources.list.d/clang.list

RUN apt-get update && \
    apt-get install -y --no-install-recommends \
    tzdata \
    software-properties-common \
    build-essential \
    wget \
    gcc \
    g++ \
    gdb \
    clang \
    clang-21 \
    clang-format-21 \
    clangd-21 \
    make \
    ninja-build \
    cmake \
    autoconf \
    automake \
    libtool \
    valgrind \
    parallel \
    rsync \
    tar \
    ffmpeg \
    mesa-common-dev \
    libglu1-mesa-dev \
    libavcodec-dev libavformat-dev libswscale-dev \
    libgstreamer-plugins-base1.0-dev libgstreamer1.0-dev \
    libpng-dev libjpeg-dev libopenexr-dev libtiff-dev libwebp-dev \
    python3 \
    python3-pip \
    python3-dev \
    python3-venv \
    unzip \
    && apt-get clean && \
    rm -rf /var/lib/apt/lists/*

# Set clang-21 as default compiler
RUN update-alternatives --install /usr/bin/c++ c++ /usr/bin/clang++-21 100 &&\
    update-alternatives --install /usr/bin/cc cc /usr/bin/clang-21 100

# Install OpenCV
ARG OPENCV_VERSION=5.1.0
RUN cd /opt && \
    wget https://github.com/opencv/opencv/archive/${OPENCV_VERSION}.zip && \
    unzip ${OPENCV_VERSION}.zip && \
    rm ${OPENCV_VERSION}.zip && \
    cd opencv-${OPENCV_VERSION} && \
    mkdir build && \
    cd build && \
    cmake -G Ninja -D CMAKE_BUILD_TYPE=Release \
    -D CMAKE_INSTALL_PREFIX=/usr/local \
    -D BUILD_EXAMPLES=OFF \
    -D BUILD_TESTS=OFF \
    -D BUILD_PERF_TESTS=OFF \
    -D BUILD_opencv_core=ON \
    -D BUILD_opencv_calib3d=ON \
    -D BUILD_opencv_video=ON \
    -D BUILD_opencv_videoio=ON \
    -D BUILD_opencv_highgui=ON \
    -D BUILD_opencv_imgproc=ON \
    -D BUILD_opencv_objdetect=ON \
    -D BUILD_opencv_dnn=ON \
    -D WITH_FFMPEG=ON \
    .. && \
    cmake --build . --config Release --parallel $(nproc) && \
    cmake --install . && \
    ldconfig && \
    rm -rf /opt/opencv-${OPENCV_VERSION}

# Install Qt 6.8.3
RUN python3 -m venv /opt/venv && \
    /opt/venv/bin/pip install pytest numpy h5py aqtinstall && \
    /opt/venv/bin/aqt install-qt linux desktop 6.8.3 -O /opt/qt6 && \
    rm -rf /root/.cache/pip
ENV PATH="/opt/venv/bin:/opt/qt6/6.8.3/gcc_64/bin:${PATH}"

# Install Qwt
ARG QWT_VERSION=6.3.0
RUN cd /opt && \
    wget https://sourceforge.net/projects/qwt/files/qwt/${QWT_VERSION}/qwt-${QWT_VERSION}.zip && \
    unzip qwt-${QWT_VERSION}.zip && \
    rm qwt-${QWT_VERSION}.zip && \
    cd qwt-${QWT_VERSION} && \
    sed -i "s+QWT_INSTALL_PREFIX[[:space:]]*=.*$+QWT_INSTALL_PREFIX=/usr+g" qwtconfig.pri && \
    qmake qwt.pro && \
    make -j$(nproc) && \
    make install && \
    cd / && rm -rf /opt/qwt-${QWT_VERSION}


# create the ci user
RUN ["useradd", "ci"]
USER "ci"
