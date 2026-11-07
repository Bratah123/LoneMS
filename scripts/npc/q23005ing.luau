--!strict
-- Edelstein Message Board (2152019): Checky's Flier goes up for Request from a Mascot (23005)
local resistance = require("lib/resistance")

local flier = resistance.item.flier
local posted = user:quest(resistance.quest.flierPosted)
if not resistance.isStarted(user, resistance.quest.mascot) or not user:hasItem(flier) then
	npc:sayOk("(The board is covered with notices from the Black Wings. There is barely any room left.)")
	return
end
if not npc:askYesNo(`(You could squeeze #b#t{flier}##k in between the notices. Post it?)`) then
	return
end
if not user:exchange({ [flier] = -1 }) then
	return
end
posted:setRecord(resistance.done)
npc:sayOk(`(You posted #t{flier}# on the board. Time to tell #p{resistance.npc.checkyTown}#.)`)
