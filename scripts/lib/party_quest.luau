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

partyQuest.quitChoice = "Quit the party quest"
partyQuest.quitPrompt = "Do you want to quit the party quest? Everyone in your party will be warped out."

-- Confirms and ends the current party quest run, warping every member out
function partyQuest.askQuit(npc: Npc, user: User, prompt: string?): boolean
	if not npc:askYesNo(prompt or partyQuest.quitPrompt) then
		return false
	end
	local run = user.partyQuest
	if run ~= nil then
		run:quit()
		return true
	end
	return false
end

-- Shows a stage hint with a choice to quit the party quest
function partyQuest.sayWithQuit(npc: Npc, user: User, text: string)
	local choice = npc:askMenu(text, { "Continue", partyQuest.quitChoice })
	if choice == 1 then
		partyQuest.askQuit(npc, user)
	end
end

-- Appends "Quit the party quest" to an NPC menu; returns nil when the user picks quit
function partyQuest.askMenuWithQuit(npc: Npc, user: User, text: string, choices: { string }): number?
	local options = table.clone(choices)
	table.insert(options, partyQuest.quitChoice)
	local choice = npc:askMenu(text, options)
	if choice == #choices then
		partyQuest.askQuit(npc, user)
		return nil
	end
	return choice
end

return partyQuest
