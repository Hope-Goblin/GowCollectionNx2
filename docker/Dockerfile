# The tools, in two images (build.sh and make-game-files make the one they need, the first time):
#   maker  turns a player's own copy of the game into the files the port reads: about half an hour to make
#   full   also builds the port itself, with the Switch 2 (kaiHEN) toolchain: about an hour
# Nothing from the game is in them. Pinned to the revisions this port was compiled with (2026-12-22).

# --- what a player needs: the recompiler's and the shaders' tools
FROM ubuntu:24.04 AS maker
ENV DEBIAN_FRONTEND=noninteractive \
    CARGO_HOME=/opt/cargo RUSTUP_HOME=/opt/rustup \
    PATH=/opt/cargo/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential git curl ca-certificates cmake ninja-build pkg-config zstd xz-utils \
    clang-20 libclang-20-dev llvm-20-dev libclang-cpp20-dev \
    python3 python3-pip python3-mako python3-yaml python3-ply python3-xxhash python3-pil \
    flex bison glslang-tools spirv-tools libdrm-dev libexpat1-dev libzstd-dev zlib1g-dev \
    gcc-14-aarch64-linux-gnu libc6-dev-arm64-cross libcairo2 fonts-dejavu-core \
 && rm -rf /var/lib/apt/lists/* \
 && pip install --break-system-packages --no-cache-dir 'meson>=1.7' capstone==5.0.7 numpy pillow cairocffi scipy
# --- uam2: the shader compiler, for the PC
RUN curl -sSf https://sh.rustup.rs | sh -s -- -y --profile minimal --default-toolchain 1.97.1 -c rust-src -c rustfmt \
 && cargo install --locked bindgen-cli cbindgen
ENV LIBCLANG_PATH=/usr/lib/llvm-20/lib CLANG_PATH=/usr/bin/clang-20
# (Mesa's nir_opt_find_array_copies reads past the end of an array and crashes on some shaders: taken out)
RUN git clone -q https://github.com/ouncebrew/uam2 /opt/uam2 \
 && git -C /opt/uam2 checkout -q 57adc81037550ed5c03bf31610fcfe2cc5db74f6 \
 && cd /opt/uam2 && meson setup build -Dbuildtype=release -Db_ndebug=true \
 && sed -i '/nir_opt_find_array_copies/d' subprojects/mesa/src/compiler/glsl/gl_nir_linker.c \
 && ninja -C build \
 && ln -s /opt/uam2/build/source/uam2 /usr/local/bin/uam2
ENV UAM2=/usr/local/bin/uam2
WORKDIR /port

# --- devkitPro with libounce, OunceVK and libkaihen (ouncebrew/ounce-devkit's own installer)
FROM devkitpro/devkita64:latest AS dkp
RUN dkp-pacman -Sy --noconfirm devkitA64 \
 && git clone -q https://github.com/ouncebrew/ounce-devkit /tmp/od \
 && git -C /tmp/od checkout -q 707bcc9f2ce4042bd34eff03b6d3f7eb2670aa2b \
 && sh /tmp/od/install.sh

FROM maker AS full
ENV DEVKITPRO=/opt/devkitpro
COPY --from=dkp /opt/devkitpro /opt/devkitpro

# --- drako3d: deko3d's API for the Switch 2 GPU
RUN git clone -q https://github.com/ouncebrew/drakotools /opt/src/drakotools \
 && git -C /opt/src/drakotools checkout -q 6569f54518b6cea88ef59c1b9486b3d163d31313 \
 && cd /opt/src/drakotools && meson setup b && ninja -C b \
 && find b -maxdepth 2 -type f -name 'drako*' -perm -u+x -exec cp {} /usr/local/bin/ \; \
 && git clone -q https://github.com/ouncebrew/drako3d /opt/drako3d \
 && git -C /opt/drako3d checkout -q 7ee3311e7ae37d00ce0a40429d74455b90400a3a \
 && make -C /opt/drako3d -j"$(nproc)" && test -f /opt/drako3d/lib/libdrako3d.a
ENV DRAKO3D=/opt/drako3d
