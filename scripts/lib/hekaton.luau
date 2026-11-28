--!strict
-- Hekaton: Blundell's squad dialog, the gate texts and the battle reward claim
local hekaton = {}

hekaton.kEvent = "hekaton"
hekaton.kBossEntryGroup = "hekaton"
-- CUIQuestLightBulb::GetHekaton reads QuestEx 32548 success, the token count
hekaton.kRewardQuestEx = 32548
hekaton.kRewardSuccessKey = "success"
-- Quest.wz 32544 starts while r is 0, the claim writes 1
hekaton.kRewardStartKey = "r"
hekaton.kRewardClaimed = "1"
hekaton.kRewardItem = 2432009

local kEvent = hekaton.kEvent

local refusalLines: { [string]: string } = {
	busy = "A squad is fighting Hekaton on this channel right now. Wait for them to come back.",
	member = "You are already in a squad.",
	none = "There is no squad to join yet. Why not form one yourself?",
	full = "That squad is already full.",
	closed = "That squad has already gone into battle.",
	field = "Squads gather here in the Northern Barracks. Come back here to sign up.",
	leader = "Only the squad leader can lead the squad into battle.",
	members = "Your squad needs more members before it can set out.",
	exists = "A squad is already gathering. Join that one instead.",
}

-- The line for a squad refusal word, the boss entry text for a gate refusal
function hekaton.refusalText(user: User, refusal: string): string
	if refusal == "cooldown" or refusal == "quest" or refusal == "item" then
		local text = user:bossEntryRefusal(hekaton.kBossEntryGroup)
		if text ~= nil then
			return text
		end
	end
	if refusal == "channel" then
		local info = user:squadInfo(kEvent)
		return string.format("Hekaton can only be challenged on #bchannel %d#k.", info.channel)
	end
	return refusalLines[refusal] or "You cannot do that right now."
end

-- Gives the tokens and clears the marker in one step, with no ask in between
function hekaton.claim(user: User): ("none" | "full" | "claimed", number)
	local count = tonumber(user:questEx(hekaton.kRewardQuestEx, hekaton.kRewardSuccessKey))
	if count == nil or count < 1 then
		return "none", 0
	end
	count = math.floor(count)
	if not user:canHold(hekaton.kRewardItem, count) or not user:gainItem(hekaton.kRewardItem, count) then
		return "full", count
	end
	local quest = user:quest(hekaton.kRewardQuestEx)
	quest:setEx(hekaton.kRewardSuccessKey, "")
	quest:setEx(hekaton.kRewardStartKey, hekaton.kRewardClaimed)
	return "claimed", count
end

function hekaton.sayClaim(npc: Npc, result: "none" | "full" | "claimed", count: number)
	if result == "claimed" then
		npc:sayOk(string.format("Here is your reward for the battle: #b#t%d# x%d#k.", hekaton.kRewardItem, count))
	elseif result == "full" then
		npc:sayOk(string.format(
			"Make room for #b%d #t%d##k in your Use inventory, then come see me again. Your reward will wait.",
			count,
			hekaton.kRewardItem
		))
	else
		npc:sayOk("You have no Hekaton battle reward waiting.")
	end
end

local function hasReward(user: User): boolean
	return user:questEx(hekaton.kRewardQuestEx, hekaton.kRewardSuccessKey) ~= ""
end

local function memberLines(info): string
	local lines = {}
	for index, name in info.members do
		table.insert(lines, string.format("%d. %s%s", index, name, if index == 1 then " (leader)" else ""))
	end
	return table.concat(lines, "\r\n")
end

local function timeLeft(seconds: number): string
	return string.format("%d:%02d", seconds // 60, seconds % 60)
end

local function sayResult(npc: Npc, user: User, refusal: string?, success: string)
	if refusal ~= nil then
		npc:sayOk(hekaton.refusalText(user, refusal))
	else
		npc:sayOk(success)
	end
end

local function removeMember(npc: Npc, user: User, info)
	local names = {}
	for index, name in info.members do
		if index > 1 then
			table.insert(names, name)
		end
	end
	if #names == 0 then
		npc:sayOk("Nobody else has joined your squad yet.")
		return
	end
	local picked = npc:askMenu("Who should leave the squad?", names)
	local name = names[picked + 1]
	if name ~= nil and user:squadRemove(kEvent, name) then
		npc:sayOk(string.format("#b%s#k is no longer in your squad.", name))
	else
		npc:sayOk("That member could not be removed.")
	end
end

local function startBattle(npc: Npc, user: User, info)
	if not npc:askYesNo(string.format(
		"Lead your squad of #b%d#k into battle against Hekaton? Everyone in the squad goes in with you, and nobody can join once you leave.",
		#info.members
	)) then
		return
	end
	npc:sayOk(hekaton.refusalText(user, user:squadStart(kEvent)))
end

-- The squad menu, opened from Blundell (2230002) in the Northern Barracks
function hekaton.talkJoin(npc: Npc, user: User)
	local info = user:squadInfo(kEvent)
	local choices: { string } = {}
	local actions: { () -> () } = {}
	local function offer(text: string, action: () -> ())
		table.insert(choices, text)
		table.insert(actions, action)
	end
	if hasReward(user) then
		offer("Claim my battle reward", function()
			local result, count = hekaton.claim(user)
			hekaton.sayClaim(npc, result, count)
		end)
	end
	local intro: string
	if not info.onChannel then
		intro = string.format("Hekaton can only be challenged on #bchannel %d#k.", info.channel)
	elseif info.state == "fighting" then
		intro = "A squad is fighting Hekaton now. Wait for them to come back."
	elseif info.state == "none" then
		intro = string.format(
			"Hekaton waits beyond the walls. A squad of up to #b%d#k can take it on.",
			info.capacity
		)
		offer("Form a squad", function()
			sayResult(
				npc,
				user,
				user:squadCreate(kEvent),
				string.format(
					"You lead the squad now. Gather your members within #b%s#k, then talk to me to start the battle.",
					timeLeft(user:squadInfo(kEvent).secondsLeft)
				)
			)
		end)
	elseif info.isLeader then
		intro = string.format(
			"Your squad (#b%d/%d#k, #b%s#k left to set out):\r\n%s",
			#info.members,
			info.capacity,
			timeLeft(info.secondsLeft),
			memberLines(info)
		)
		offer("Remove a member", function()
			removeMember(npc, user, info)
		end)
		offer("Start the battle", function()
			startBattle(npc, user, info)
		end)
		offer("Disband the squad", function()
			if npc:askYesNo("Disband your squad?") then
				user:squadLeave(kEvent)
				npc:sayOk("Your squad has disbanded.")
			end
		end)
	elseif info.isMember then
		intro = string.format(
			"You are in #b%s#k's squad (#b%d/%d#k, #b%s#k left to set out):\r\n%s",
			info.leader or "",
			#info.members,
			info.capacity,
			timeLeft(info.secondsLeft),
			memberLines(info)
		)
		offer("Leave the squad", function()
			user:squadLeave(kEvent)
			npc:sayOk("You left the squad.")
		end)
	else
		intro = string.format(
			"#b%s#k is gathering a squad (#b%d/%d#k, #b%s#k left to set out).",
			info.leader or "",
			#info.members,
			info.capacity,
			timeLeft(info.secondsLeft)
		)
		offer("Join the squad", function()
			sayResult(npc, user, user:squadJoin(kEvent), "You joined the squad. Wait here until the leader sets out.")
		end)
	end
	if #choices == 0 then
		npc:sayOk(intro)
		return
	end
	local picked = npc:askMenu(intro, choices)
	local action = actions[picked + 1]
	if action ~= nil then
		action()
	end
end

-- Blundell "Withdraw" (2230208) inside the battlefield
function hekaton.talkHome(npc: Npc, user: User)
	local field = user.field
	if field.encounterCleared then
		local result, count = hekaton.claim(user)
		if result == "full" then
			hekaton.sayClaim(npc, result, count)
			return
		end
		if result == "claimed" then
			npc:sayNext(string.format(
				"Well fought. Here is your reward: #b#t%d# x%d#k. I will take you back now.",
				hekaton.kRewardItem,
				count
			))
		elseif not npc:askYesNo("Head back to the Northern Barracks?") then
			return
		end
		user:leaveInstance()
		return
	end
	if npc:askYesNo("Leave the battle? You cannot come back.") then
		user:leaveInstance()
	end
end

return hekaton
