local luhtp = require("luhtp.init")

local server = luhtp.server:new()

server:use(luhtp.cors())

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

server:get("/ws", function (req, res, client)
    local ws_client, protocol = luhtp.ws.upgrade(req, client)
    if not ws_client then return end

    print("New client connected protocol: ", protocol)

    while not ws_client.closed do
        local opcode, payload = ws_client:receive()

        if not opcode then
            break
        end

        if opcode == ws_client.TEXT then
            print("Receive TEXT:", payload)
            ws_client:send(ws_client.TEXT, "Эхо: " .. payload)

        elseif opcode == ws_client.PING then
            print("Receive PING")
            ws_client:send(ws_client.PONG, payload)

        elseif opcode == ws_client.CLOSE then
            local code, reason = ws_client.decode_close(payload)
            print("Client connection close:", code, reason)
            ws_client:close()
        else
            print(opcode, payload)
        end
    end
end)

server:listen("127.0.0.1", 8090, true)