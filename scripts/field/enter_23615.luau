--!strict
-- Road to the Mine 1 (931060030), every entry: the Black Wings Lackey questions the Xenon, then the goon of Getting Caught?! (23615)
local direction = require("lib/direction")
local resistance = require("lib/resistance")
local xenon = require("lib/xenon")

-- The Map.wz ground floor of 931060030, east of the sp portal
local lackeyX, lackeyY = 648, 28

local caught = user:quest(xenon.quest.gettingCaught)
if caught.state ~= xenon.kStarted then
	return
end
if user.instanceId == xenon.kSharedInstance then
	resistance.enterSolo(user, field.id, xenon.event.caught)
	return
end
if caught:canComplete() or field:mobCount(xenon.mob.goon) > 0 then
	return
end
direction.begin(user, { lock = false })
local lackey = field:spawnNpc(xenon.npc.lackey, lackeyX, lackeyY)
direction.talk(user, {
	{ speaker = xenon.npc.lackey, text = "Hey, you there. Where did the other guy go? I don't know your face..." },
	{ player = true, text = "Relax. I'm one of you." },
	{ speaker = xenon.npc.lackey, text = "Are you, now? Funny, you look a lot like someone in the orders Gelimer sent around." },
	{ player = true, text = "You have the wrong person." },
	{ speaker = xenon.npc.lackey, text = "Maybe. I'd better ask Gelimer himself. You're coming with me!" },
	{ player = true, text = "(So much for acting casual.)" },
})
direction.finish(user)
field:removeNpc(lackey)
field:spawnMobs(xenon.mob.goon, lackeyX, lackeyY)
user:message("Defeat the Black Wings and escape!")
