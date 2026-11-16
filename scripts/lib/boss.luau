--!strict
local boss = {}

local function timesText(count: number): string
	if count == 1 then
		return "1 time"
	end
	return `{count} times`
end

function boss.entriesText(user: User, group: string): string
	local left = user:bossEntriesLeft(group)
	return `{timesText(left)} out of {user:bossEntryLimit(group)} {bossEntryResetText(group)}`
end

function boss.checkEntry(npc: Npc, user: User, group: string): boolean
	if #user:partyMembers(true) < #user:partyMembers() then
		npc:sayOk("Please enter once your entire party has gathered.")
		return false
	end
	local blocked = user:bossEntryBlocked(group, true)
	if blocked == nil then
		return true
	end
	npc:sayOk(bossEntryBlockedText(group, blocked))
	return false
end

return boss
