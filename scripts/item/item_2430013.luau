--!strict
-- Item.wz spec script item_2430013, shared by the Star Planet mount coupons 2432994-2433003
local rewards = require("lib/star_planet_rewards")

local code = user:useStarPlanetMountCoupon(item.id)
if code == rewards.claim.done then
	npc:sayOk("You learned a new riding skill! It lasts until the end of this Star Planet round or until your grade falls.")
elseif code == rewards.claim.notEligible then
	npc:sayOk("Your Star Planet grade is too low to use this coupon.")
elseif code == rewards.claim.notFound then
	npc:sayOk("Nothing happens when you use this item right now.")
else
	npc:sayOk(rewards.refusal(code))
end
