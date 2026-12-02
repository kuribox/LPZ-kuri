#!/bin/sh
cd "$(dirname "$0")/.." && mkdir -p ref && cd ref
for r in ZiZc3/VI-Patch gangouskhan/gk-lpz HSgod/ps5-fpsunlocker-gta6; do n=${r#*/}; [ -d $n ] && git -C $n pull -q || git clone -q --depth 1 https://github.com/$r.git $n; done
