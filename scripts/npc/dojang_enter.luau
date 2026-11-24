--!strict
if user.dojangMode ~= nil then
	if npc:askYesNo("Leave the Dojo? You won't be able to rejoin this run.") then
		user:leaveDojang()
	end
	return
end

if user.fieldId ~= 925020001 then
	return
end

-- Dojo Points are QuestEx 14434 point, which data/shop/2091011.toml prices in
local DOJO_POINT_QUEST = 14434
local DOJO_SHOP = 2091011

local modes: { "normal" | "hard" | "ranked" } = { "normal", "hard", "ranked" }
local mode = npc:askMenu("Choose a challenge. To enter together, gather your party here and have the leader speak to me.", {
	`Normal (Lv. 90+) - {user:dojangEntriesLeft("normal")} entries left today`,
	`Hard (Lv. 120+) - {user:dojangEntriesLeft("hard")} entries left today`,
	`Ranked (Lv. 130+) - {user:dojangEntriesLeft("ranked")} entries left today`,
	`Dojo Point Shop - {tonumber(user:questEx(DOJO_POINT_QUEST, "point")) or 0} Dojo Points`,
})
if mode == #modes then
	npc:openShop(DOJO_SHOP)
	return
end
local refusal = user:enterDojang(modes[mode + 1])
if refusal ~= nil then
	npc:sayOk(refusal)
end
