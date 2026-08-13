package.cpath = package.cpath .. ";./bin/?.so"

table.clear  = require("table.clear")
table.new    = require("table.new")
table.unpack = unpack or table.unpack

local lunet  = require("lunet")
local logs   = require("luhtp.logs")
local server = require("luhtp.server")

local luhtp = {
    sleep     = lunet.sleep,
    spawn     = lunet.spawn,
    server    = server,
    __VERSION = "1.0"
}

logs:write("info", string.format("luhtp v%s", luhtp.__VERSION))

return luhtp