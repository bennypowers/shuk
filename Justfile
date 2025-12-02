# These are just convenience scripts, NOT a build system!

appid := env("SHUK_APPID", "dev.bennypowers.Shuk")
manifest := "./build-aux/flatpak/" + appid + ".json"
branch := env("SHUK_BRANCH", "main")
just := just_executable()

alias run := run-base

run-base: build-base
    ./build/src/shuk

build-base:
    meson setup build --wipe
    ninja -C build

build-flatpak $manifest=manifest $branch=branch:
    #!/usr/bin/env bash
    set -xeuo pipefail
    flatpak --user remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo

    FLATPAK_BUILDER_DIR=$(realpath ".flatpak-builder")
    BUILDER_ARGS+=(--default-branch="${branch}")
    BUILDER_ARGS+=(--state-dir="${FLATPAK_BUILDER_DIR}/flatpak-builder")
    BUILDER_ARGS+=("--user")
    BUILDER_ARGS+=("--ccache")
    BUILDER_ARGS+=("--force-clean")
    BUILDER_ARGS+=("--install")
    BUILDER_ARGS+=("--disable-rofiles-fuse")
    BUILDER_ARGS+=("${FLATPAK_BUILDER_DIR}/build-dir")
    BUILDER_ARGS+=("${manifest}")

    if which flatpak-builder &>/dev/null ; then
        flatpak-builder "${BUILDER_ARGS[@]}"
    else
        flatpak run org.flatpak.Builder "${BUILDER_ARGS[@]}"
    fi

build-flatpak-bundle $appid=appid:
    flatpak build-export repo "${FLATPAK_BUILDER_DIR}/build-dir"
    flatpak build-bundle repo "${appid}".flatpak "${appid}"

build-rpm:
    #!/usr/bin/env bash
    mkdir -p rpmbuild
    podman run --rm -i -v .:/build:Z -v ./rpmbuild:/root/rpmbuild:Z registry.fedoraproject.org/fedora:latest <<'EOF'
    set -xeuo pipefail
    dnf install -y rpmdevtools
    mkdir -p $HOME/rpmbuild/SOURCES
    RPMDIR="/build/build-aux/rpm"
    cp "${RPMDIR}"/* $HOME/rpmbuild/SOURCES
    spectool -agR "${RPMDIR}"/shuk.spec
    dnf builddep -y "${RPMDIR}"/shuk.spec
    rpmbuild -bb "${RPMDIR}"/shuk.spec
    EOF

[private]
default:
    @{{ just }} --list

# Check just Syntax
[group('just')]
check:
    #!/usr/bin/bash
    find . -type f -name "*.just" | while read -r file; do
    	echo "Checking syntax: $file"
    	{{ just }} --unstable --fmt --check -f $file
    done
    echo "Checking syntax: Justfile"
    {{ just }} --unstable --fmt --check -f Justfile

# Fix {{ just }} Syntax
[group('{{ just }}')]
fix:
    #!/usr/bin/bash
    find . -type f -name "*.just" | while read -r file; do
    	echo "Checking syntax: $file"
    	{{ just }} --unstable --fmt -f $file
    done
    echo "Checking syntax: Justfile"
    {{ just }} --unstable --fmt -f Justfile || { exit 1; }

# Update translation (.po) files from source code
update-po:
    #!/usr/bin/env bash
    set -euo pipefail
    cd po
    # Generate .pot template from source files
    xgettext --files-from=POTFILES.in \
        --directory=.. \
        --output=shuk.pot \
        --from-code=UTF-8 \
        --add-comments \
        --keyword=_ \
        --keyword=N_ \
        --keyword=C_:1c,2 \
        --keyword=NC_:1c,2 \
        --package-name=shuk \
        --msgid-bugs-address=''
    # Update all .po files
    for po in *.po; do
        echo "Updating $po..."
        msgmerge --update --backup=none "$po" shuk.pot
    done
    echo "✓ Translation files updated"

# Clean obsolete entries from .po files
clean-po:
    #!/usr/bin/env bash
    set -euo pipefail
    cd po
    for po in *.po; do
        echo "Cleaning $po..."
        msgattrib --no-obsolete --output-file="$po.tmp" "$po"
        mv "$po.tmp" "$po"
    done
    echo "✓ Obsolete entries removed"

update-flatpak:
