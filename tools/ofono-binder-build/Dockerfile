# arm64 build environment matching Ubuntu Touch 24.04-2.x (noble + repo.ubports.com)
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
# Build-only container: the UBports repo is marked trusted instead of importing its key.
# repo.ubports.com publishes no source packages, so the plugin source comes from
# upstream git (mer-hybris) at the version installed on the phone.
RUN echo 'deb [trusted=yes] http://repo.ubports.com/ 24.04-2.x main' > /etc/apt/sources.list.d/ubports.list \
 && printf 'Package: *\nPin: origin repo.ubports.com\nPin-Priority: 1001\n' > /etc/apt/preferences.d/ubports.pref \
 && apt-get update \
 && apt-get install -y --no-install-recommends build-essential ca-certificates git pkg-config libglib2.0-dev \
 && echo "== candidate -dev packages:" \
 && apt-cache --names-only search 'gbinder|mce-glib|glibutil|^ofono' | sort \
 && pkgs="" \
 && for re in '^libgbinder-dev' 'gbinder-radio.*-dev' 'mce-glib.*-dev' '^libglibutil.*-dev' '^ofono-sailfish.*-dev'; do \
      p=$(apt-cache --names-only search "$re" | cut -d' ' -f1 | head -1); \
      echo "== $re -> ${p:-NOT FOUND}"; pkgs="$pkgs $p"; \
    done \
 && apt-get install -y --no-install-recommends $pkgs \
 && echo "== ofono-sailfish-dev files:" && { dpkg -L ofono-sailfish-dev | grep -E '\.pc$|/slot\.h$' || true; } \
 && pc=$(dpkg -L ofono-sailfish-dev | grep -E '\.pc$' | head -1) \
 && if [ "$(basename "$pc")" != ofono.pc ]; then mkdir -p /usr/lib/pkgconfig && ln -sf "$pc" /usr/lib/pkgconfig/ofono.pc; fi \
 && echo "== ofono pkg-config: cflags $(pkg-config --cflags ofono) plugindir $(pkg-config --variable=plugindir ofono)" \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
