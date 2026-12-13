# arm64 build environment matching Ubuntu Touch 24.04-2.x (noble + repo.ubports.com)
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
# Build-only container: the UBports repo is marked trusted instead of importing its key.
RUN echo 'deb [trusted=yes] http://repo.ubports.com/ 24.04-2.x main' > /etc/apt/sources.list.d/ubports.list \
 && printf 'Package: *\nPin: origin repo.ubports.com\nPin-Priority: 1001\n' > /etc/apt/preferences.d/ubports.pref \
 && apt-get update \
 && apt-get install -y --no-install-recommends devscripts equivs build-essential ca-certificates git fakeroot
COPY control /tmp/push-control
RUN apt-get update && cd /tmp && mk-build-deps --install --remove \
      --tool 'apt-get -y --no-install-recommends -o Debug::pkgProblemResolver=yes' /tmp/push-control \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
