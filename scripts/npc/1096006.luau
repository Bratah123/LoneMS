--!strict
-- Cutter (1096006), Bedroom (912060500) and Nautilus Harbor (120000000): the way to Kyrin, and Cannoneer Trailblazing 1 (1427)
local advancement = require("lib/job_advancement")
local cannoneer = require("lib/cannoneer")

local kyrinsRoom = cannoneer.field.navigationRoom
local cannoneerJob = advancement.firstJobs[cannoneer.quest.jobAdvancement].job

if cannoneer.isStarted(user, cannoneer.quest.jobAdvancement) then
	npc:sayOk(`Go through the door and meet #b#p{cannoneer.npc.kyrin}##k in the #m{kyrinsRoom}#. She'll make your promotion to Cannoneer official.`)
	return
end
if user.subJob == advancement.cannoneerSubJob and user.job == cannoneerJob and user.level >= advancement.secondJobLevel then
	local trailblazing = user:quest(cannoneer.quest.trailblazing1)
	if trailblazing.state == cannoneer.kStarted then
		npc:sayOk(`#b#p{cannoneer.npc.kyrin}##k is waiting in the #m{kyrinsRoom}#.`)
		return
	end
	if trailblazing.state == cannoneer.kNotStarted then
		npc:sayNext("How's that cannon working out for you? You look like you've gotten pretty good with it.")
		if not npc:askAccept(`You're ready for the Pirate 2nd Job Advancement. #b#p{cannoneer.npc.kyrin}##k will tell you the details.`) then
			npc:sayOk("Come see me when you're ready.")
			return
		end
		if not trailblazing:start(npc.id) then
			npc:sayOk("Hmm, not yet. Come back to me later.")
			return
		end
		npc:sayOk(`#b#p{cannoneer.npc.kyrin}##k is waiting in the #m{kyrinsRoom}#.`)
		return
	end
end
npc:sayOk("I'm Cutter, the man behind the weapons of the pirates. If they get stronger, you got me to thank for it!")
