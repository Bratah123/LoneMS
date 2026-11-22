--!strict
-- Party quest entry for NPC scripts: the refusal lines and the shared start dialog
local partyQuest = {}

-- user:checkPartyQuest results, PartyQuestRefusal names on the server
partyQuest.refusalText = {
	noParty = "You need to be in a party to enter.",
	notLeader = "Only the party leader can start the party quest. Have your leader talk to me.",
	notInEntryField = "You cannot enter from here.",
	tooFew = "Your party does not have enough members in this map.",
	tooMany = "Your party has too many members in this map.",
	wholeParty = "Every party member must be in this map.",
	levelTooLow = "A party member's level is too low for this party quest.",
	levelTooHigh = "A party member's level is too high for this party quest.",
	dailyLimit = "A party member has no entries left for today.",
	requiredQuest = "A party member has not finished the quest this party quest needs.",
	busy = "A party member is busy right now.",
	inAnotherRun = "A party member is already in a party quest.",
	alreadyRunning = "Your party is already inside.",
	channelFull = "Every room is in use. Please try again later.",
	tooFast = "Please wait a moment and try again.",
	unavailable = "This party quest is not available right now.",
}

-- The line for a refusal name, the generic one for a name this list lacks
function partyQuest.refusal(result: string): string
	return partyQuest.refusalText[result] or partyQuest.refusalText.unavailable
end

-- Checks the party, then starts the event with it. False after a refusal line
function partyQuest.start(npc: Npc, user: User, event: string): boolean
	local result, line = user:checkPartyQuest(event)
	if result == "memberRule" and type(line) == "string" then
		npc:sayOk(line)
		return false
	end
	if result ~= "ok" then
		npc:sayOk(partyQuest.refusal(result))
		return false
	end
	user:createInstance(event, nil, true)
	return true
end

-- "Entries today: n / limit", empty when the party quest has no daily limit
function partyQuest.dailyLine(user: User, event: string): string
	local limit = user:partyQuestLimit(event)
	if limit <= 0 then
		return ""
	end
	return `Entries today: {user:partyQuestCount(event)} / {limit}`
end

return partyQuest
