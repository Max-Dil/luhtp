#!/bin/bash
CURRENT_DIR=$(pwd)

echo "Build luhtp utils"
make
mv ws_tools.so bin/ws_tools.so
mv ws_frame.so bin/ws_frame.so

echo "Build httpc"
cd "$CURRENT_DIR/deps/httpc" || exit 1
make
mv httpc.so "$CURRENT_DIR/bin/httpc.so"

echo "Build cjson"
cd "$CURRENT_DIR/deps/cjson" || exit 1
mkdir -p build && cd build
cmake clean
cmake ..
make
cp cjson.so "$CURRENT_DIR/bin/cjson.so"
cd "$CURRENT_DIR"
rm -rf "$CURRENT_DIR/deps/cjson/build"

echo "Build lunet"
cd "$CURRENT_DIR/deps/lunet" || exit 1

chmod +x build.sh
./build.sh

if [ -f "build/lunet" ]; then
    cp build/lunet "$CURRENT_DIR/lunet"
    echo "File lunet succefully copy"
    rm -rf build
else
    echo "Error: lunet not found"
    exit 1
fi