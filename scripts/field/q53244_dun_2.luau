--!strict
-- Node 1 of the Black Barrier Cave (552000070): Han's client is Burke. QR 53248 ends Secret Rendezvous (53244)
local direction = require("lib/direction")
local jett = require("lib/jett")

local burke = jett.npc.burke

if not jett.isStarted(user, jett.quest.rendezvous) then
	direction.finish(user)
	return
end
user:forcedInput("none")
direction.talk(user, {
	{ player = true, text = "Burke?! You're Han's client?" },
	{ speaker = burke, text = "So the stray survived the crash. I'll take that Matter Disassembler, thank you." },
	{ speaker = burke, text = "The Black Wings want your core, and only your family's blood can wake its power. Without you, it's a pretty paperweight." },
	{ player = true, text = "Then why let me walk out of here?" },
	{ speaker = burke, text = "Don't make me change my mind. Go back to your broker... and tell him the payment is on its way." },
})
if user:hasItem(jett.item.matterDisassembler) then
	user:removeItem(jett.item.matterDisassembler)
end
user:quest(jett.quest.rendezvousRecord):setRecord(jett.recordDone)
direction.finish(user)
user:warp(jett.field.magatia)
