local luhtp = require("luhtp.init")

local server = luhtp.server:new()

server:get("/", function (req, res, client)
    res:send("Hello, world!")
end)

server:listen("127.0.0.1", 8090, true)