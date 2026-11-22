--!strict
local text = {}

function text.item(id: number): string
    return `#t{id}#`
end

function text.itemIcon(id: number): string
    return `#i{id}#`
end

function text.npc(id: number): string
    return `#p{id}#`
end

function text.map(id: number): string
    return `#m{id}#`
end

function text.mob(id: number): string
    return `#o{id}#`
end

function text.blue(value: string): string
    return `#b{value}#k`
end

function text.red(value: string): string
    return `#r{value}#k`
end

function text.bold(value: string): string
    return `#e{value}#n`
end

function text.commas(value: number): string
    local digits = tostring(math.floor(math.abs(value))):reverse():gsub("(%d%d%d)", "%1,"):reverse()
    if digits:sub(1, 1) == "," then
        digits = digits:sub(2)
    end
    return if value < 0 then `-{digits}` else digits
end

return text
