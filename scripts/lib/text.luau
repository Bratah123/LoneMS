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

return text
