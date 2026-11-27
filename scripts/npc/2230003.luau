--!strict
-- Hirrel (2230003), Kritias Town Hall 241000120, no Npc.wz script: levels the Inverse Codex worn in the pocket slot for Anti-magic Stones
local inverseCodex = 1162018
local antiMagicStone = 4009005

local quote = user:quoteInverseCodex()
if quote == nil then
	npc:sayOk(`Welcome to the Town Hall of Kritias. If you ever carry the #b#t{inverseCodex}##k, wear it in your pocket slot and I can strengthen it with #b#t{antiMagicStone}##k. Keilbarren in the Marketplace sells the book.`)
	return
end
if quote.cost == 0 then
	npc:sayOk(`Your #b#t{inverseCodex}##k has reached level #b{quote.level}#k. There is nothing more I can teach it.`)
	return
end
local held = user:itemCount(antiMagicStone)
if not npc:askYesNo(`Your #b#t{inverseCodex}##k is level #b{quote.level}#k. Raising it to level #b{quote.level + 1}#k costs #b{quote.cost} #t{antiMagicStone}##k (you have #b{held}#k). Shall I begin?`) then
	npc:sayOk("Come back whenever you are ready.")
	return
end
local upgraded, reason = user:upgradeInverseCodex(quote.level, quote.cost)
if not upgraded then
	npc:sayOk(reason)
	return
end
local after = user:quoteInverseCodex()
local level = if after ~= nil then after.level else quote.level + 1
npc:sayOk(`The stones' power flows into the book. Your #b#t{inverseCodex}##k is now level #b{level}#k.`)
