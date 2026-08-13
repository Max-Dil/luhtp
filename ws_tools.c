#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <time.h>

#include <lua.h>
#include <lauxlib.h>

#define ROL32(val, n) (((val) << (n)) | ((val) >> (32 - (n))))

static void sha1_transform(uint32_t state[5], const uint8_t buffer[64]) {
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
    uint32_t w[80];
    int i;

    for (i = 0; i < 16; i++) {
        w[i] = ((uint32_t)buffer[i * 4] << 24) |
               ((uint32_t)buffer[i * 4 + 1] << 16) |
               ((uint32_t)buffer[i * 4 + 2] << 8) |
               ((uint32_t)buffer[i * 4 + 3]);
    }
    for (i = 16; i < 80; i++) {
        w[i] = ROL32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }

    for (i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) {
            f = (b & c) | ((~b) & d);
            k = 0x5A827999;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDC;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6;
        }

        uint32_t temp = ROL32(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = ROL32(b, 30);
        b = a;
        a = temp;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

static void sha1(const uint8_t *data, size_t len, uint8_t out[20]) {
    uint32_t state[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    uint64_t bitlen = (uint64_t)len * 8;
    uint8_t block[64];
    size_t i = 0;

    while (len >= 64) {
        sha1_transform(state, data);
        data += 64;
        len -= 64;
    }

    memcpy(block, data, len);
    block[len++] = 0x80;

    if (len > 56) {
        memset(block + len, 0, 64 - len);
        sha1_transform(state, block);
        memset(block, 0, 56);
    } else {
        memset(block + len, 0, 56 - len);
    }

    block[56] = (uint8_t)(bitlen >> 56);
    block[57] = (uint8_t)(bitlen >> 48);
    block[58] = (uint8_t)(bitlen >> 40);
    block[59] = (uint8_t)(bitlen >> 32);
    block[60] = (uint8_t)(bitlen >> 24);
    block[61] = (uint8_t)(bitlen >> 16);
    block[62] = (uint8_t)(bitlen >> 8);
    block[63] = (uint8_t)(bitlen);

    sha1_transform(state, block);

    for (i = 0; i < 5; i++) {
        out[i * 4]     = (uint8_t)(state[i] >> 24);
        out[i * 4 + 1] = (uint8_t)(state[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(state[i] >> 8);
        out[i * 4 + 3] = (uint8_t)(state[i]);
    }
}

static int l_sha1(lua_State *L) {
    size_t len;
    const char *msg = luaL_checklstring(L, 1, &len);
    uint8_t hash[20];
    sha1((const uint8_t *)msg, len, hash);
    lua_pushlstring(L, (const char *)hash, 20);
    return 1;
}

static const char b64_table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void base64_encode_impl(const uint8_t *src, size_t len, char *out) {
    size_t i = 0, j = 0;
    for (; i + 2 < len; i += 3) {
        out[j++] = b64_table[(src[i] >> 2) & 0x3F];
        out[j++] = b64_table[((src[i] & 0x03) << 4) | ((src[i + 1] & 0xF0) >> 4)];
        out[j++] = b64_table[((src[i + 1] & 0x0F) << 2) | ((src[i + 2] & 0xC0) >> 6)];
        out[j++] = b64_table[src[i + 2] & 0x3F];
    }
    if (i < len) {
        out[j++] = b64_table[(src[i] >> 2) & 0x3F];
        if (i + 1 == len) {
            out[j++] = b64_table[(src[i] & 0x03) << 4];
            out[j++] = '=';
        } else {
            out[j++] = b64_table[((src[i] & 0x03) << 4) | ((src[i + 1] & 0xF0) >> 4)];
            out[j++] = b64_table[(src[i + 1] & 0x0F) << 2];
        }
        out[j++] = '=';
    }
    out[j] = '\0';
}

static int l_base64_encode(lua_State *L) {
    size_t len;
    const char *data = luaL_checklstring(L, 1, &len);
    size_t out_len = 4 * ((len + 2) / 3);
    
    char stack_buf[512];
    char *buf = (out_len <= sizeof(stack_buf)) ? stack_buf : (char *)malloc(out_len + 1);
    if (!buf) return luaL_error(L, "Out of memory");

    base64_encode_impl((const uint8_t *)data, len, buf);
    lua_pushlstring(L, buf, out_len);

    if (buf != stack_buf) free(buf);
    return 1;
}

static int l_parse_url(lua_State *L) {
    size_t len;
    const char *url = luaL_checklstring(L, 1, &len);

    const char *p = strstr(url, "://");
    if (!p) {
        return luaL_error(L, "Invalid URL:%s", url);
    }

    size_t proto_len = p - url;
    char proto[16];
    if (proto_len >= sizeof(proto)) proto_len = sizeof(proto) - 1;
    for (size_t i = 0; i < proto_len; i++) {
        proto[i] = (char)tolower((unsigned char)url[i]);
    }
    proto[proto_len] = '\0';

    p += 3;
    const char *slash = strchr(p, '/');
    const char *address_end = slash ? slash : (url + len);
    size_t addr_len = address_end - p;

    char address[256];
    if (addr_len >= sizeof(address)) addr_len = sizeof(address) - 1;
    memcpy(address, p, addr_len);
    address[addr_len] = '\0';

    char host[256];
    int port = 0;
    char *colon = strrchr(address, ':');

    if (colon) {
        size_t host_len = colon - address;
        memcpy(host, address, host_len);
        host[host_len] = '\0';
        port = atoi(colon + 1);
    } else {
        strcpy(host, address);
        if (strcmp(proto, "ws") == 0) port = 80;
        else if (strcmp(proto, "wss") == 0) port = 443;
    }

    const char *uri = slash ? slash : "/";
    if (*uri == '\0') uri = "/";

    lua_pushstring(L, proto);
    lua_pushstring(L, host);
    lua_pushinteger(L, port);
    lua_pushstring(L, uri);
    return 4;
}

static int l_generate_key(lua_State *L) {
    uint8_t key[16];
    FILE *f = fopen("/dev/urandom", "rb");
    if (f) {
        if (fread(key, 1, 16, f) != 16) {
            for (int i = 0; i < 16; i++) key[i] = rand() & 0xFF;
        }
        fclose(f);
    } else {
        for (int i = 0; i < 16; i++) key[i] = rand() & 0xFF;
    }

    char b64[25];
    base64_encode_impl(key, 16, b64);
    lua_pushlstring(L, b64, 24);
    return 1;
}

static int l_read_int8(lua_State *L) {
    size_t len;
    const char *str = luaL_checklstring(L, 1, &len);
    lua_Integer pos = luaL_optinteger(L, 2, 1);

    if (pos < 1 || (size_t)pos > len) {
        return luaL_error(L, "read_int8: out of bounds");
    }

    const uint8_t *p = (const uint8_t *)str + (pos - 1);
    lua_pushinteger(L, pos + 1);
    lua_pushinteger(L, p[0]);
    return 2;
}

static int l_read_int16(lua_State *L) {
    size_t len;
    const char *str = luaL_checklstring(L, 1, &len);
    lua_Integer pos = luaL_optinteger(L, 2, 1);

    if (pos < 1 || (size_t)pos + 1 > len) {
        return luaL_error(L, "read_int16: out of bounds");
    }

    const uint8_t *p = (const uint8_t *)str + (pos - 1);
    uint32_t val = ((uint32_t)p[0] << 8) | (uint32_t)p[1];

    lua_pushinteger(L, pos + 2);
    lua_pushinteger(L, val);
    return 2;
}

static int l_read_int32(lua_State *L) {
    size_t len;
    const char *str = luaL_checklstring(L, 1, &len);
    lua_Integer pos = luaL_optinteger(L, 2, 1);

    if (pos < 1 || (size_t)pos + 3 > len) {
        return luaL_error(L, "read_int32: out of bounds");
    }

    const uint8_t *p = (const uint8_t *)str + (pos - 1);
    uint32_t val = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                   ((uint32_t)p[2] << 8)  | (uint32_t)p[3];

    lua_pushinteger(L, pos + 4);
    lua_pushinteger(L, val);
    return 2;
}

static int l_write_int8(lua_State *L) {
    uint32_t v = (uint32_t)luaL_checkinteger(L, 1);
    char buf[1] = { (char)(v & 0xFF) };
    lua_pushlstring(L, buf, 1);
    return 1;
}

static int l_write_int16(lua_State *L) {
    uint32_t v = (uint32_t)luaL_checkinteger(L, 1);
    char buf[2] = {
        (char)((v >> 8) & 0xFF),
        (char)(v & 0xFF)
    };
    lua_pushlstring(L, buf, 2);
    return 1;
}

static int l_write_int32(lua_State *L) {
    uint32_t v = (uint32_t)luaL_checkinteger(L, 1);
    char buf[4] = {
        (char)((v >> 24) & 0xFF),
        (char)((v >> 16) & 0xFF),
        (char)((v >> 8) & 0xFF),
        (char)(v & 0xFF)
    };
    lua_pushlstring(L, buf, 4);
    return 1;
}

int luaopen_ws_tools(lua_State *L) {
    srand((unsigned int)time(NULL));

    lua_newtable(L);

    lua_pushcfunction(L, l_sha1);
    lua_setfield(L, -2, "sha1");

    lua_newtable(L);
    lua_pushcfunction(L, l_base64_encode);
    lua_setfield(L, -2, "encode");
    lua_setfield(L, -2, "base64");

    lua_pushcfunction(L, l_parse_url);
    lua_setfield(L, -2, "parse_url");

    lua_pushcfunction(L, l_generate_key);
    lua_setfield(L, -2, "generate_key");

    lua_pushcfunction(L, l_read_int8);
    lua_setfield(L, -2, "read_int8");

    lua_pushcfunction(L, l_read_int16);
    lua_setfield(L, -2, "read_int16");

    lua_pushcfunction(L, l_read_int32);
    lua_setfield(L, -2, "read_int32");

    lua_pushcfunction(L, l_write_int8);
    lua_setfield(L, -2, "write_int8");

    lua_pushcfunction(L, l_write_int16);
    lua_setfield(L, -2, "write_int16");

    lua_pushcfunction(L, l_write_int32);
    lua_setfield(L, -2, "write_int32");

    return 1;
}