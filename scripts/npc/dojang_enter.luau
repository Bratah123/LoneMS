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

local modes: { "normal" | "hard" | "ranked" } = { "normal", "hard", "ranked" }
local mode = npc:askMenu("Choose a challenge. To enter together, gather your party here and have the leader speak to me.", {
	`Normal (Lv. 90+) - {user:dojangEntriesLeft("normal")} entries left today`,
	`Hard (Lv. 120+) - {user:dojangEntriesLeft("hard")} entries left today`,
	`Ranked (Lv. 130+) - {user:dojangEntriesLeft("ranked")} entries left today`,
})
local refusal = user:enterDojang(modes[mode + 1])
if refusal ~= nil then
	npc:sayOk(refusal)
end
