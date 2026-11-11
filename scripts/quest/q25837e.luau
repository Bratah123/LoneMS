--!strict
-- Challenge: Recharge! (25837), end script, quest window: complete at QR 25838 of 5 or more
local angelicBuster = require("lib/angelic_buster")

local eskalade = angelicBuster.eskalade(npc)
local done = tonumber(user:quest(angelicBuster.quest.rechargeRecord).record) or 0
local left = angelicBuster.kRechargeChallengeCount - done

if left > 0 then
	eskalade:sayOk(`You've Recharged #b{done}#k times so far. Just #e#b{left} more#n#k to go!`)
	return
end
eskalade:sayNext("Look at you, Recharging like a pro! My power never felt so... so... appreciated.")
if not quest:complete() then
	eskalade:sayOk("Hmm, something's off. Talk to me again in a moment.")
	return
end
eskalade:sayOk("You can call yourself a Recharge master now. Not as masterful as me, of course.")
