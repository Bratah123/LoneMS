--!strict
-- Rex's Hyena Coupon (2430335), Item.wz spec script consume_2430335: teaches riding skill 80001319
local shammos = require("lib/shammos")

local skillId = shammos.skill.rexHyena
if user:skillLevel(skillId) > 0 then
	npc:sayOk("You already know the #bRex's Hyena#k riding skill.")
	return
end

if not user:hasItem(item.id, 1) then
	return
end

if not user:teachSkill(skillId, 1, 1) then
	npc:sayOk("You cannot learn the #bRex's Hyena#k riding skill right now.")
	return
end

user:removeItem(item.id, 1)
npc:sayOk("You learned the #bRex's Hyena#k riding skill!")
