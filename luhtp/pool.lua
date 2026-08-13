local pool = {}
pool.__index = pool

function pool:new(asize, tsize, max_size, meta)
    max_size = max_size or 10000

    local obj = {
        _asize = asize or 0,
        _tsize = tsize or 0,
        _max   = max_size,
        _count = 0,
        _items = table.new(max_size, 0),
        _meta  = meta
    }

    return setmetatable(obj, pool)
end

function pool:get()
    local count = self._count
    if count > 0 then
        local item = self._items[count]
        self._items[count] = nil
        self._count = count - 1
        return item
    end

    local obj = table.new(self._asize, self._tsize)
    if self._meta then
        return setmetatable(obj, self._meta)
    end
    return obj
end

function pool:free(item)
    local count = self._count
    if count < self._max then
        table.clear(item)
        count = count + 1
        self._items[count] = item
        self._count = count
    end
end

return pool