#!/bin/bash

[ ! -f "./lunet" ] && {
    echo "Build lunet..."
    cd deps/lunet && chmod +x build.sh && ./build.sh && cp build/lunet ../../
    cd ../../
}

./lunet main.lua