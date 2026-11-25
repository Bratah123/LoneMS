--!strict
-- Ryan D. (1540107), Celebrity Photo Op: one photo, worth the pose he strikes
local rewards = require("lib/star_planet_rewards")

local code, points = user:takeStarPlanetPhoto(1540107)
if code == rewards.claim.done then
	npc:sayOk(`Say cheese! What a shot. That pose is worth #b{points}#k Star Points.`)
elseif code == rewards.claim.alreadyClaimed then
	npc:sayOk("We already took a photo together. Give the other fans a chance!")
else
	npc:sayOk("The photo op is over. See you at the next one!")
end
