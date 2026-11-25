--!strict
-- Sierra Grace (1540108), Celebrity Photo Op: one photo, worth the pose she strikes
local rewards = require("lib/star_planet_rewards")

local code, points = user:takeStarPlanetPhoto(1540108)
if code == rewards.claim.done then
	npc:sayOk(`Smile! That one's a keeper. My pose is worth #b{points}#k Star Points.`)
elseif code == rewards.claim.alreadyClaimed then
	npc:sayOk("We already have a photo together. Let the other fans have a turn!")
else
	npc:sayOk("The photo op is over. See you at the next one!")
end
