--!strict
-- Miracle Cube Fragment (2430112), Item.wz spec script consume_2430112.
-- Its String.wz text: 5 fragments for a Potential Scroll, 10 for an
-- Advanced Potential Scroll
local potentialScroll = 2049401
local advancedPotentialScroll = 2049400
local rewards = {
	{ fragments = 5, item = potentialScroll },
	{ fragments = 10, item = advancedPotentialScroll },
}

local owned = user:itemCount(item.id)
local choice = npc:askMenu("You have " .. owned .. " Miracle Cube Fragments. What would you like to trade them for?", {
	"#t" .. potentialScroll .. "# (5 fragments)",
	"#t" .. advancedPotentialScroll .. "# (10 fragments)",
	"Nothing for now.",
})
local reward = rewards[choice + 1]
if reward == nil then
	return
end
if owned < reward.fragments then
	npc:sayOk("You need " .. reward.fragments .. " Miracle Cube Fragments for that.")
	return
end
if not user:exchange({ [item.id] = -reward.fragments, [reward.item] = 1 }) then
	npc:sayOk("Please make sure you have room in your Use tab.")
	return
end
npc:sayOk("Here is your #t" .. reward.item .. "#.")
