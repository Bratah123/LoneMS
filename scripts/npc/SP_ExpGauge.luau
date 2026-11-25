--!strict
-- The Exp button of the Star Planet window (CP 576 selector 4), spoken by Pom Pom (1540100)
local rewards = require("lib/star_planet_rewards")

local percent = user:starPlanetExpGauge()
if percent < 25 then
	npc:sayOk(`Your EXP gauge is at #b{percent}%#k. Earn more Star Points today to fill it to at least 25%!`)
	return
end
if not npc:askYesNo(`Your EXP gauge is at #b{percent}%#k. Would you like your EXP coupon now? You can only receive one a day.`) then
	return
end
local code, coupon = user:redeemStarPlanetExpGauge()
if code == rewards.claim.done then
	npc:sayOk(`Here you go: #i{coupon}# #t{coupon}#. It disappears after a day, so use it soon!`)
else
	npc:sayOk(rewards.refusal(code))
end
