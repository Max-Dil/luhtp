local util = {}

function util.url_decode(str)
    str = string.gsub(str, "%+", " ")
    return string.gsub(str, "%%(%x%x)", function(hex)
        return string.char(tonumber(hex, 16))
    end)
end

function util.parse_query_string(query)
    local params = {}
    if not query or query == "" then return params end

    for key, value in string.gmatch(query, "([^&=]+)=([^&=]*)") do
        key = util.url_decode(key)
        value = util.url_decode(value)
        params[key] = value
    end

    return params
end

function util.trim(str)
    return string.match(str, "^%s*(.-)%s*$") or str
end

function util.get_file_extension(filename)
    return filename:match("^.+(%..+)$")
end

function util.file_exists(path)
    local file = io.open(path, "r")
    if file then
        file:close()
        return true
    end
    return false
end

return util