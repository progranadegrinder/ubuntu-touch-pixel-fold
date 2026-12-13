# arm64 build environment matching Ubuntu Touch 24.04-2.x (noble + repo.ubports.com)
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
# Build-only container: the UBports repo is marked trusted instead of importing its key.
RUN echo 'deb [trusted=yes] http://repo.ubports.com/ 24.04-2.x main' > /etc/apt/sources.list.d/ubports.list \
 && printf 'Package: *\nPin: origin repo.ubports.com\nPin-Priority: 1001\n' > /etc/apt/preferences.d/ubports.pref \
 && apt-get update \
 && apt-get install -y --no-install-recommends build-essential pkg-config libgbinder-dev libglibutil-dev libglib2.0-dev \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
