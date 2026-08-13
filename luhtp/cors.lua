local cors = function(options)
    options = options or {}
    local allowed_origins = options.origins or {"*"}
    local allowed_methods = options.methods or {"GET", "POST", "PUT", "DELETE", "PATCH", "OPTIONS", "HEAD"}
    local allowed_headers = options.headers or {"Content-Type", "Authorization", "X-Requested-With"}
    local allow_credentials = options.credentials or false
    local max_age = options.max_age or 86400

    local trim = function(str)
        return str:gsub("^%s+", ""):gsub("%s+$", "")
    end

    local origins_lookup = {}
    for _, origin in ipairs(allowed_origins) do
        origins_lookup[origin] = true
    end

    local methods_lookup = {}
    for _, method in ipairs(allowed_methods) do
        methods_lookup[method] = true
    end

    return function(req, res, next)
        local origin = req.headers.origin

        local current_origin = "*"

        if origin then
            if origins_lookup[origin] then
                current_origin = origin
            elseif origins_lookup["*"] then
                current_origin = "*"
            else
                current_origin = "null"
            end
        end

        if allow_credentials and current_origin == "*" then
            current_origin = origin or "null"
        end

        res:set_header("Access-Control-Allow-Origin", current_origin)
        res:set_header("Access-Control-Allow-Methods", table.concat(allowed_methods, ", "))
        res:set_header("Access-Control-Allow-Headers", table.concat(allowed_headers, ", "))

        if allow_credentials and current_origin ~= "*" then
            res:set_header("Access-Control-Allow-Credentials", "true")
        end

        if max_age then
            res:set_header("Access-Control-Max-Age", tostring(max_age))
        end

        if req.method == "OPTIONS" then
            local requested_method = req.headers["access-control-request-method"]
            if requested_method and not methods_lookup[requested_method] then
                res:status(405):json({ error = "Method not allowed by CORS policy: " .. tostring(requested_method) })
                return
            end

            local requested_headers = req.headers["access-control-request-headers"]
            if requested_headers then
                local headers = {}
                for header in requested_headers:gmatch("[^,]+") do
                    header = trim(header)
                    table.insert(headers, header)
                end

                for _, header in ipairs(headers) do
                    local allowed = false
                    for _, allowed_header in ipairs(allowed_headers) do
                        if header:lower() == allowed_header:lower() then
                            allowed = true
                            break
                        end
                    end
                    if not allowed then
                        res:status(400):json({ error = "Header not allowed by CORS policy: " .. header })
                        return
                    end
                end
            end

            res:status(204):send("true")
            return
        end

        if not methods_lookup[req.method] then
            res:status(405):json({ error = "Method not allowed by CORS policy" })
            return
        end

        next()
    end
end

return cors