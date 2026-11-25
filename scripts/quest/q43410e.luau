--!strict
-- Daily goal 43410 (play 10), end script: Reward Points and Star Points
local rewards = require("lib/star_planet_rewards")

local code = user:completeStarPlanetDailyGoal(quest.id)
if code == rewards.claim.done then
	npc:sayOk("Goal complete! Here are your Reward Points and Star Points.")
else
	npc:sayOk(rewards.refusal(code))
end
