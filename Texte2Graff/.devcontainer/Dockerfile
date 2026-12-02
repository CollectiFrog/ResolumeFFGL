# Texte2Graff : chaîne de compilation, sans rien installer sur la machine Windows.
# - cross-compilation Windows x64 (MinGW-w64, threads posix) pour la DLL FFGL chargée par Arena
# - compilation Linux native (gcc, clang) pour les tests du cœur : unitaires, sanitizers, endurance
FROM debian:bookworm-slim

ARG USERNAME=dev
ARG USER_UID=1000
ARG USER_GID=1000

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential clang clang-tidy clang-format gdb \
      cmake ninja-build pkg-config \
      g++-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64 \
      libgl-dev libegl-dev libglfw3-dev libegl-mesa0 libgl1-mesa-dri \
      git ca-certificates curl unzip python3 \
 && update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix \
 && update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix \
 && rm -rf /var/lib/apt/lists/*

RUN groupadd --gid ${USER_GID} ${USERNAME} \
 && useradd --uid ${USER_UID} --gid ${USER_GID} -m -s /bin/bash ${USERNAME}

USER ${USERNAME}
WORKDIR /work
