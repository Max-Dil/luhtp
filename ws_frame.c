#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

#include <lua.h>
#include <lauxlib.h>

static int l_encode(lua_State *L) {
    size_t len = 0;
    const char *data = lua_isnoneornil(L, 1) ? "" : luaL_checklstring(L, 1, &len);

    int opcode = lua_isnone(L, 2) ? 1 : luaL_checkinteger(L, 2);
    int masked = lua_isnone(L, 3) ? 0 : lua_toboolean(L, 3);
    int fin    = lua_isnone(L, 4) ? 1 : lua_toboolean(L, 4);

    uint8_t header[14];
    int hlen = 0;

    header[0] = (fin ? 0x80 : 0) | (opcode & 0x0F);
    uint8_t mask_bit = masked ? 0x80 : 0;

    if (len < 126) {
        header[1] = mask_bit | len;
        hlen = 2;
    } else if (len <= 0xFFFF) {
        header[1] = mask_bit | 126;
        header[2] = (len >> 8) & 0xFF;
        header[3] = len & 0xFF;
        hlen = 4;
    } else {
        header[1] = mask_bit | 127;
        uint64_t l = len;
        header[2] = (l >> 56) & 0xFF;
        header[3] = (l >> 48) & 0xFF;
        header[4] = (l >> 40) & 0xFF;
        header[5] = (l >> 32) & 0xFF;
        header[6] = (l >> 24) & 0xFF;
        header[7] = (l >> 16) & 0xFF;
        header[8] = (l >> 8) & 0xFF;
        header[9] = l & 0xFF;
        hlen = 10;
    }

    uint8_t mask_key[4];
    if (masked) {
        mask_key[0] = rand() & 0xFF;
        mask_key[1] = rand() & 0xFF;
        mask_key[2] = rand() & 0xFF;
        mask_key[3] = rand() & 0xFF;
        header[hlen++] = mask_key[0];
        header[hlen++] = mask_key[1];
        header[hlen++] = mask_key[2];
        header[hlen++] = mask_key[3];
    }

    char stack_buf[8192];
    char *buf = (hlen + len <= sizeof(stack_buf)) ? stack_buf : (char *)malloc(hlen + len);
    if (!buf) return luaL_error(L, "Out of memory in encode");

    memcpy(buf, header, hlen);

    if (masked) {
        for (size_t i = 0; i < len; i++) {
            buf[hlen + i] = data[i] ^ mask_key[i % 4];
        }
    } else {
        memcpy(buf + hlen, data, len);
    }

    lua_pushlstring(L, buf, hlen + len);

    if (buf != stack_buf) free(buf);
    return 1;
}

static int l_decode(lua_State *L) {
    size_t elen;
    const char *encoded = luaL_checklstring(L, 1, &elen);

    if (elen < 2) {
        lua_pushnil(L);
        lua_pushinteger(L, 2 - elen);
        return 2;
    }

    uint8_t b0 = encoded[0];
    uint8_t b1 = encoded[1];

    int fin = (b0 & 0x80) != 0;
    int opcode = b0 & 0x0F;
    int masked = (b1 & 0x80) != 0;
    uint64_t payload_len = b1 & 0x7F;

    size_t pos = 2;

    if (payload_len == 126) {
        if (elen < 4) {
            lua_pushnil(L);
            lua_pushinteger(L, 4 - elen);
            return 2;
        }
        payload_len = ((uint8_t)encoded[2] << 8) | (uint8_t)encoded[3];
        pos = 4;
    } else if (payload_len == 127) {
        if (elen < 10) {
            lua_pushnil(L);
            lua_pushinteger(L, 10 - elen);
            return 2;
        }
        payload_len = 0;
        for (int i = 0; i < 8; i++) {
            payload_len = (payload_len << 8) | (uint8_t)encoded[pos++];
        }
    }

    uint8_t mask_key[4];
    if (masked) {
        if (elen < pos + 4) {
            lua_pushnil(L);
            lua_pushinteger(L, pos + 4 - elen);
            return 2;
        }
        mask_key[0] = encoded[pos++];
        mask_key[1] = encoded[pos++];
        mask_key[2] = encoded[pos++];
        mask_key[3] = encoded[pos++];
    }

    if (elen < pos + payload_len) {
        lua_pushnil(L);
        lua_pushinteger(L, pos + payload_len - elen);
        return 2;
    }

    char stack_buf[8192];
    char *out = (payload_len <= sizeof(stack_buf)) ? stack_buf : (char *)malloc(payload_len);
    if (!out) return luaL_error(L, "Out of memory in decode");

    const char *payload_in = encoded + pos;
    if (masked) {
        for (size_t i = 0; i < payload_len; i++) {
            out[i] = payload_in[i] ^ mask_key[i % 4];
        }
    } else {
        memcpy(out, payload_in, payload_len);
    }

    lua_pushlstring(L, out, payload_len);
    lua_pushboolean(L, fin);
    lua_pushinteger(L, opcode);
    lua_pushlstring(L, encoded + pos + payload_len, elen - (pos + payload_len));
    lua_pushboolean(L, masked);

    if (out != stack_buf) free(out);
    return 5;
}

static int l_encode_close(lua_State *L) {
    if (lua_gettop(L) == 0 || lua_isnil(L, 1)) {
        lua_pushliteral(L, "");
        return 1;
    }
    
    int code = luaL_checkinteger(L, 1);
    size_t rlen = 0;
    const char *reason = luaL_optlstring(L, 2, "", &rlen);
    
    char stack_buf[256];
    char *buf = (rlen + 2 <= sizeof(stack_buf)) ? stack_buf : (char *)malloc(rlen + 2);
    if (!buf) return luaL_error(L, "Out of memory");
    
    buf[0] = (code >> 8) & 0xFF;
    buf[1] = code & 0xFF;
    memcpy(buf + 2, reason, rlen);
    
    lua_pushlstring(L, buf, rlen + 2);
    if (buf != stack_buf) free(buf);
    return 1;
}

static int l_decode_close(lua_State *L) {
    size_t len;
    const char *data = lua_isnoneornil(L, 1) ? NULL : luaL_checklstring(L, 1, &len);
    if (!data || len < 2) {
        lua_pushnil(L);
        lua_pushnil(L);
        return 2;
    }
    
    int code = ((uint8_t)data[0] << 8) | (uint8_t)data[1];
    lua_pushinteger(L, code);
    
    if (len > 2) {
        lua_pushlstring(L, data + 2, len - 2);
    } else {
        lua_pushnil(L);
    }
    return 2;
}

int luaopen_ws_frame(lua_State *L) {
    srand((unsigned int)time(NULL));

    lua_newtable(L);

    lua_pushcfunction(L, l_encode);
    lua_setfield(L, -2, "encode");

    lua_pushcfunction(L, l_decode);
    lua_setfield(L, -2, "decode");

    lua_pushcfunction(L, l_encode_close);
    lua_setfield(L, -2, "encode_close");

    lua_pushcfunction(L, l_decode_close);
    lua_setfield(L, -2, "decode_close");

    lua_pushinteger(L, 0); lua_setfield(L, -2, "CONTINUATION");
    lua_pushinteger(L, 1); lua_setfield(L, -2, "TEXT");
    lua_pushinteger(L, 2); lua_setfield(L, -2, "BINARY");
    lua_pushinteger(L, 8); lua_setfield(L, -2, "CLOSE");
    lua_pushinteger(L, 9); lua_setfield(L, -2, "PING");
    lua_pushinteger(L, 10); lua_setfield(L, -2, "PONG");

    return 1;
}