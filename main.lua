local luhtp = require("luhtp.init")

local server = luhtp.server:new()

server:get("/", function (req, res, client)
    res:send("Hello, world!")
end)

local shutdown = function (success, err)
    if success then
        print("Server shutdown")
        server:close()
        luhtp:close()
        os.exit()
    else
        print("Server shutdown error", err)
    end
end

luhtp.signal.register("INT",  shutdown)
luhtp.signal.register("TERM", shutdown)
luhtp.signal.register("HUP",  shutdown)
luhtp.signal.register("QUIT", shutdown)

server:listen("127.0.0.1", 8090, true)