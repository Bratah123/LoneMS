--!strict
-- The Phantom advancements: the Orbis (2410), Ariant (2411) and Leafre (2412) vaults and Gaston's reminders
local phantom = require("lib/phantom")

local advancement = {}

local me = phantom.me
local quest = phantom.quest
local field = phantom.field

export type Vault = {
	-- The selfStart quest whose start act moves the Phantom next to the vault
	opening: number,
	-- Its infoNumber record, written when the Phantom arrives there
	openingRecord: number,
	-- The selfStart quests that run inside the vault
	inside: { number },
	fromJob: number,
	-- The opening quest's Check.img lvmin, checked here as Lumiere refuses its start
	minLevel: number,
	-- Its guards spawn only on entry, so the inside quest must run first
	insideFirst: boolean,
	outside: number,
	entrance: number,
	vault: number,
	event: string,
	city: number,
}

advancement.vaults = {
	orbis = {
		opening = quest.erstwhileVault,
		openingRecord = quest.erstwhileVaultRecord,
		inside = { quest.thatsSoRaven },
		fromJob = phantom.job.phantom1,
		minLevel = 30,
		insideFirst = false,
		outside = field.smallPark,
		entrance = field.orbisVaultEntrance,
		vault = field.orbisVault,
		event = phantom.event.orbisVault,
		city = 200000000,
	},
	ariant = {
		opening = quest.poorAndRich,
		openingRecord = quest.poorAndRichRecord,
		inside = { quest.theLowdown },
		fromJob = phantom.job.phantom2,
		minLevel = 60,
		insideFirst = true,
		outside = field.overlookedArea,
		entrance = field.ariantVaultEntrance,
		vault = field.ariantVault,
		event = phantom.event.ariantVault,
		city = 260000000,
	},
	leafre = {
		opening = quest.whatsInAPhantom,
		openingRecord = quest.whatsInAPhantomRecord,
		inside = { quest.expensiveAcquisition, quest.empressAndThief },
		fromJob = phantom.job.phantom3,
		minLevel = 100,
		insideFirst = false,
		outside = field.lushForest,
		entrance = field.leafreVaultEntrance,
		vault = field.leafreVault,
		event = phantom.event.leafreVault,
		city = 240000000,
	},
}
local vaultOrder: { Vault } = { advancement.vaults.orbis, advancement.vaults.ariant, advancement.vaults.leafre }

local function anyStarted(user: User, quests: { number }): boolean
	for _, id in quests do
		if phantom.isStarted(user, id) then
			return true
		end
	end
	return false
end

-- At the vault: its opening quest's record, so the quest window can complete it
function advancement.markOpening(user: User, vault: Vault)
	if not phantom.isPhantom(user) or not phantom.isStarted(user, vault.opening) then
		return
	end
	if phantom.markRecord(user, vault.openingRecord) then
		user:message(`This is the place. Complete "{user:quest(vault.opening).name}" in the quest window, then accept the next quest.`, "notice")
	end
end

-- The portal into a vault entrance: a private copy while one of its quests runs
function advancement.enterVault(user: User, vault: Vault)
	if not phantom.isPhantom(user) then
		user:message("Only Phantoms may enter.")
		return
	end
	if anyStarted(user, vault.inside) then
		user:createInstance(vault.event, vault.entrance)
	end
	if phantom.isStarted(user, vault.opening) then
		if not vault.insideFirst then
			user:createInstance(vault.event, vault.entrance)
		end
		user:message(`I should finish "{user:quest(vault.opening).name}" in the quest window before I go in.`)
		return
	end
	if phantom.isCompleted(user, vault.opening) then
		for _, id in vault.inside do
			if not phantom.isCompleted(user, id) then
				user:message(`My vault is locked tight. I should accept "{user:quest(id).name}" in the quest window first.`)
				return
			end
		end
	end
	user:message("There is nothing left in this vault that I need.")
end

-- A vault entrance's field script: the user's private copy, entered only while a quest runs
function advancement.enterEntrance(user: User, fieldId: number, vault: Vault): boolean
	if not phantom.isPhantom(user) then
		return false
	end
	if not anyStarted(user, vault.inside) and not phantom.isStarted(user, vault.opening) then
		return false
	end
	phantom.enterSolo(user, fieldId, vault.event)
	advancement.markOpening(user, vault)
	return true
end

-- The kill target of a vault quest, once per copy while its kill is not counted yet
function advancement.spawnGuard(user: User, questId: number, mob: number, x: number): boolean
	if user.instanceId == phantom.kSharedInstance or not phantom.isStarted(user, questId) then
		return false
	end
	if phantom.isKilled(user, questId) or user.field:mobCount(mob) > 0 then
		return false
	end
	user.field:spawnMobs(mob, x, phantom.kVaultFloorY)
	return true
end

-- The door from a vault entrance to the vault, shut while a guard stands
function advancement.openVaultDoor(user: User, vault: Vault, guard: number, notice: string, ready: boolean)
	if user.field:mobCount(guard) > 0 then
		user:message(notice)
		return
	end
	if not ready then
		user:message("The vault door is still locked tight.")
		return
	end
	user:warp(vault.vault, phantom.portal.vaultOut)
end

-- Gaston in Lumiere: the next vault, started and travelled to without the quest window
function advancement.gastonGuide(npc: Npc, user: User): boolean
	for _, vault in vaultOrder do
		local opening = user:quest(vault.opening)
		-- Lumiere's fieldLimit 0x40 fails notInTeleportItemLimitedField, so the start is forced
		if user.job == vault.fromJob and user.level >= vault.minLevel and opening.state == phantom.kNotStarted then
			phantom.talk(npc, {
				phantom.by(phantom.npc.gaston, `Master, you have grown strong again. Your old notes should still be in your vault near #m{vault.city}#.`),
			})
			if not npc:askYesNo(`Shall I set you down at #m{vault.outside}#?`) then
				npc:sayOk("Whenever you are ready, Master. The quest window will remind you.")
				return true
			end
			if not opening:forceStart() then
				npc:sayOk("Hmm, something seems amiss. Let us try that again later.")
				return true
			end
			user:warp(vault.outside)
			return true
		end
		if opening.state == phantom.kStarted or anyStarted(user, vault.inside) then
			npc:sayOk(`Your vault near #m{vault.city}# is waiting for you, Master. It is behind #m{vault.outside}#.`)
			return true
		end
		if opening.state == phantom.kCompleted then
			for _, id in vault.inside do
				local inside = user:quest(id)
				if inside.state == phantom.kNotStarted then
					npc:sayOk(`You have not finished at your vault near #m{vault.city}#, Master. Accept "{inside.name}" in your quest window.`)
					return true
				end
			end
		end
	end
	return false
end

-- The record, the quest, the job: one vault's last NPC
function advancement.finishVault(npc: Npc, user: User, step: phantom.Advance, idle: string)
	if not phantom.isStarted(user, step.quest) or user.job ~= step.fromJob then
		npc:sayOk(idle)
		return
	end
	phantom.advance(npc, user, step)
end

local second: phantom.Advance = {
	quest = quest.thatsSoRaven,
	record = quest.thatsSoRavenRecord,
	fromJob = phantom.job.phantom1,
	toJob = phantom.job.phantom2,
	medal = phantom.medal.withoutATrace,
	skills = phantom.secondJobSkills,
	lines = {
		me("Let's see... 'A History of Ribbon Pigs' first edition... that's not it. 'The Great Mushroom Uprising'... why did I even steal this? Ah, there we are! I'll be back to my old self in no time!"),
	},
	closing = me("Judgment Draw was in here as well? Lucky me! I believe that one will show up in the... Beginner Skill window?"),
}

local third: phantom.Advance = {
	quest = quest.theLowdown,
	record = quest.theLowdownRecord,
	fromJob = phantom.job.phantom2,
	toJob = phantom.job.phantom3,
	medal = phantom.medal.mindOfTheRaven,
	lines = {
		me("Here they are. Every technique I ever learned in Ariant, written down in my own beautiful hand. And Raven said writing things down was for the soft in the brain."),
	},
	closing = me("It's all coming back to me now. The rich of Ariant never stood a chance."),
}

local fourth: phantom.Advance = {
	quest = quest.empressAndThief,
	record = quest.empressAndThiefRecord,
	fromJob = phantom.job.phantom3,
	toJob = phantom.job.phantom4,
	medal = phantom.medal.oneWhoRemembers,
	skills = phantom.fourthJobSkills,
	lines = {
		me("You always wore that silly little smile to make your advisors think everything was alright. You always were too concerned about everybody else..."),
	},
	closing = me("And now you give me the skill book I was looking for. What a dear."),
}

advancement.second = second
advancement.third = third
advancement.fourth = fourth

return advancement
