--!strict
-- The Inner Ability unlock quests 12394 to 12396 and the Circulator claim 3994

local innerAbility = {}

-- The Circulator each Honor Level gives, which quest 3994 hands out when it did not fit
innerAbility.circulator = 2702000
-- Quest 3994 completes once this quest record is "1", the server's mark of an unclaimed Circulator
innerAbility.unclaimedRecord = 3995

-- Opens the given line (1 to 3) and passes the quest, which has no demand or act to finish
function innerAbility.unlock(npc: Npc, user: User, quest: Quest, line: number)
	if quest.state ~= 0 then
		return
	end
	if user.innerAbilityLines < line and not user:unlockInnerAbility() then
		return
	end
	if not quest:forceStart() or not quest:forceComplete() then
		return
	end
	npc:sayOk(`You have unlocked a new #bInner Ability#k. Open the #bAbility#k tab of your stat window to see it.`)
end

-- Quest 3994: the Circulator an Honor Level could not give
function innerAbility.claim(npc: Npc, user: User, quest: Quest)
	if user:quest(innerAbility.unclaimedRecord).record ~= "1" then
		return
	end
	if not user:canHold(innerAbility.circulator) then
		npc:sayOk("Make room in your #bUse#k tab to receive the Circulator.")
		return
	end
	if not quest:complete() then
		return
	end
	user:quest(innerAbility.unclaimedRecord):setRecord("0")
	user:gainItem(innerAbility.circulator)
end

return innerAbility
