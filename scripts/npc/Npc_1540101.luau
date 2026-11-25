--!strict
-- Hop Hop, Shining Star's Secretary (1540101): a Shining Star's message on the Electronic Display
local rewards = require("lib/star_planet_rewards")

local code = user:canPostScreenMessage()
if code == rewards.claim.notEligible then
	npc:sayOk("Only our Shining Stars may put a message on the Electronic Display.")
	return
elseif code == rewards.claim.tooSoon then
	npc:sayOk("You put up a message not long ago. Please wait 10 minutes between messages.")
	return
elseif code ~= rewards.claim.done then
	npc:sayOk(rewards.refusal(code))
	return
end

local answer = npc:askScreenShinningStarMsg()
local text = string.match(answer, "^%-?%d+,(.*)$")
if text == nil or text == "" then
	return
end
code = user:postScreenMessage(text)
if code == rewards.claim.done then
	npc:sayOk("Your message will be on the Electronic Display shortly!")
else
	npc:sayOk(rewards.refusal(code))
end
