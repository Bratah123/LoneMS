--!strict
-- The Xenon line from Secret Plaza to 3612: the lessons, Veritas, the advancements and the Black Wings Hat
local resistance = require("lib/resistance")
local xenon = require("lib/xenon")

local advancement = {}

export type Advancement = {
	from: number,
	job: number,
	medal: number,
	controller: number,
	-- A beginner skill the advancement teaches with it
	skill: number?,
}

-- 23611 (Promessa Escape from its QuestInfo text), 23612 and 23616
advancement.secondJob = {
	from = xenon.job.first,
	job = xenon.job.second,
	medal = xenon.medal.secretAgent,
	controller = xenon.controllers[3],
	skill = xenon.skill.promessaEscape,
} :: Advancement
advancement.thirdJob = {
	from = xenon.job.second,
	job = xenon.job.third,
	medal = xenon.medal.captainFreedom,
	controller = xenon.controllers[4],
} :: Advancement
advancement.fourthJob = {
	from = xenon.job.third,
	job = xenon.job.fourth,
	medal = xenon.medal.borderPatrol,
	controller = xenon.controllers[5],
} :: Advancement

local equipRoom = "Clear a slot in your #bEquip#k inventory first. Your medal and your new controller go there."
local notReady = "You are not ready for this yet. Check the quest's requirements and come back."

-- The medal unless held, and the next controller for the previous one. True when the worn one is swapped in place
local function plannedItems(user: User, step: Advancement): ({ [number]: number }, boolean)
	local items: { [number]: number } = {}
	if not user:hasItem(step.medal) and not user:isWearing(step.medal) then
		items[step.medal] = 1
	end
	if user:hasItem(step.controller) or user:isWearing(step.controller) then
		return items, false
	end
	local previous = xenon.previousController(step.controller)
	if previous ~= nil and user:isWearing(previous) then
		return items, true
	end
	if previous ~= nil and user:hasItem(previous) then
		items[previous] = -1
	end
	items[step.controller] = 1
	return items, false
end

-- Room first, then the quest through its act, the job (SP and master levels), the medal, the controller and the skill
function advancement.advance(npc: Npc, user: User, quest: Quest, step: Advancement): boolean
	if user.job ~= step.from then
		log(`[Xenon] {user.name} job {user.job} cannot take quest {quest.id} to job {step.job}`)
		npc:sayOk(notReady)
		return false
	end
	local items, swapWorn = plannedItems(user, step)
	local gives = next(items) ~= nil
	if gives and not user:canExchange(items) then
		npc:sayOk(equipRoom)
		return false
	end
	if quest.state == xenon.kNotStarted and not quest:start() then
		npc:sayOk(notReady)
		return false
	end
	if quest.state == xenon.kStarted and not quest:complete() then
		npc:sayOk(notReady)
		return false
	end
	if quest.state ~= xenon.kCompleted then
		return false
	end
	if not user:setJob(step.job) then
		log(`[Xenon] {user.name} quest {quest.id} completed but job {step.job} was refused`)
		return false
	end
	if gives then
		user:exchange(items)
	end
	if swapWorn and not user:wearNewEquip(step.controller) then
		user:exchange({ [step.controller] = 1 })
	end
	local skill = step.skill
	if skill ~= nil and user:skillLevel(skill) <= 0 then
		user:teachSkill(skill, xenon.beginnerSkillLevel, xenon.beginnerSkillLevel)
	end
	return true
end

local function teach(user: User, skill: number)
	if user:skillLevel(skill) <= 0 then
		user:teachSkill(skill, xenon.beginnerSkillLevel, xenon.beginnerSkillLevel)
	end
end

-- A skill lesson: the lines, the quest started and completed through its act, then the skill
local function lesson(npc: Npc, user: User, quest: Quest, skill: number, lines: { resistance.Line }, closing: string)
	resistance.talk(npc, lines)
	if quest.state == xenon.kNotStarted and not quest:start() then
		npc:sayOk("Hmm, your frame isn't ready for this one yet. Let's try again later.")
		return
	end
	if quest.state == xenon.kStarted and not quest:complete() then
		npc:sayOk("Hmm, that didn't take. Let's try again later.")
		return
	end
	teach(user, skill)
	npc:sayOk(closing)
end

-- 23606 The Supply System (q23606s, or Roo-D in Veritas): Supply Surplus
function advancement.supplySystem(npc: Npc, user: User, quest: Quest)
	lesson(npc, user, quest, xenon.skill.supplySurplus, {
		"Hey, #h #! Hold still a second. Your core has been humming strangely since you woke up, and I think I know why.",
		"It's your #bSupply System#k. Your core stores power and refills it by itself, one unit every few seconds. Taking a hit or dodging one can top it up too.",
		"Some of your skills burn that power, so keep an eye on the gauge. The fuller it is, the stronger your frame runs!",
	}, "There, it's switched on. Now go show the Black Wings what a Xenon can do!")
end

-- 23608 Modal Shift (q23608s, or Roo-D): Modal Shift, after the 2nd job
function advancement.modalShift(npc: Npc, user: User, quest: Quest)
	lesson(npc, user, quest, xenon.skill.modalShift, {
		"You got promoted! That means your frame can finally handle #bModal Shift#k.",
		"Some of your skills hide a second attack mode. Use Modal Shift together with one of them to switch, and use it again to switch back.",
	}, "All set! Mix it into your fights and see what works.")
end

-- 23610 Secret Instructions (q23610s): the masked messenger hands over the Resistance Orders
function advancement.secretInstructions(npc: Npc, user: User, quest: Quest)
	local tonero = npc:speaker(xenon.npc.tonero)
	local ordersId = xenon.item.resistanceOrders
	if user.job ~= xenon.job.first then
		tonero:sayOk("Hm? These orders are for someone else. Forget you saw me.")
		return
	end
	if not tonero:askAccept(`#b#h0##k.\rI was asked to deliver this #t{ordersId}# to you, so take it.`) then
		tonero:sayOk("You don't want it? It's the duty of the Shadow Merchants to complete all jobs. I'll be waiting.")
		return
	end
	local orders = { [ordersId] = 1 }
	if not user:canExchange(orders) then
		tonero:sayOk("Your #bUse#k inventory is full. Make a slot, then call for me again.")
		return
	end
	if quest.state == xenon.kNotStarted and not quest:start() then
		tonero:sayOk("Now is not a good time. I'll find you later.")
		return
	end
	user:exchange(orders)
	tonero:sayOk(`(The masked man is already gone. Open the #b#t{ordersId}##k in your Use inventory to read them.)`, { playerSpeaks = true })
end

-- Saves where the user came from (shared fields only), completes 23610 on the way, then Veritas
function advancement.toVeritas(user: User, portalId: number?): never
	if user.instanceId == xenon.kSharedInstance and user.fieldId ~= xenon.field.veritas then
		local record = user:quest(xenon.quest.veritasReturn)
		record:setEx("field", tostring(user.fieldId))
		record:setEx("portal", if portalId ~= nil then tostring(portalId) else "")
	end
	local orders = user:quest(xenon.quest.secretInstructions)
	if orders.state == xenon.kStarted then
		orders:forceComplete()
	end
	return user:warp(xenon.field.veritas, xenon.portal.veritasArrival)
end

-- consume_2431239: Claudine's letter, then Veritas for a user who agrees, the orders used up
function advancement.readOrders(npc: Npc, user: User, item: Item)
	local ordersId = item.id
	local claudine = npc:speaker(xenon.npc.claudine)
	resistance.talk(claudine, {
		"#b#h ##k, finding you took some doing, which tells me you're hiding well. Don't mind the odd courier. He's paid not to ask questions.",
		"The Resistance and the Alliance have opened a secret research command to study the strange events spreading across Maple World. They need field agents, and I believe they can help you in return.",
	})
	if not claudine:askYesNo(`Their base is called #b#m{xenon.field.veritas}##k. A portal in the #b#m{xenon.field.aquarium}##k leads there.\r\n\r\n#r(Yes moves you there now.)#k`) then
		claudine:sayOk(`(You can still walk there. The portal is in the #m{xenon.field.aquarium}#.)`, { playerSpeaks = true })
		return
	end
	if bit32.band(user.field.fieldLimit, xenon.kTeleportItemLimit) ~= 0 then
		claudine:sayOk("(Something here blocks the signal. Try again somewhere else.)", { playerSpeaks = true })
		return
	end
	if not user:exchange({ [ordersId] = -1 }) then
		return
	end
	if user.fieldId == xenon.field.veritas then
		local orders = user:quest(xenon.quest.secretInstructions)
		if orders.state == xenon.kStarted then
			orders:forceComplete()
		end
		claudine:sayOk("(You are already in Veritas. Time to find whoever is in charge here.)", { playerSpeaks = true })
		return
	end
	advancement.toVeritas(user, nil)
end

-- 23611 Veritas's Finest (q23611e, or Dreamboat): 3610 with the Secret Agent medal, the Quad Core Controller and Promessa Escape
function advancement.veritasFinest(npc: Npc, user: User, quest: Quest)
	resistance.talk(npc, {
		"Ah, you must be the one Claudine wrote about. I'm Professor Dreamboat, and this is #bVeritas#k, the Resistance's research command.",
		"We study the strange happenings around Maple World that might trace back to the Black Mage. Plenty of scholars, very few people who can walk into danger and walk back out.",
		{ me = "Someone is tracking me. If I stay out in the open, they will find me." },
		"Then you'll be safest here. Nothing scans through these walls. And while you work for us, we'll work on your little tracking problem.",
	})
	if not npc:askYesNo("So, will you be the one and only #bspecial agent#k of Veritas?\r\n\r\n#b(Accept the 2nd job advancement.)#k") then
		npc:sayOk("Take your time. The offer stands.")
		return
	end
	if not advancement.advance(npc, user, quest, advancement.secondJob) then
		return
	end
	npc:sayNext("Welcome aboard, special agent #h #!")
	npc:sayNextPrev(`One of our engineers built a transport called the #bPromessa#k. Use #b#q{xenon.skill.promessaEscape}##k to call it from anywhere and come straight back here.`)
	npc:sayPrev("It looks ridiculous, I know. But it flies.")
end

-- 23612 Only the Brave (q23612s, or Promathus): the start, then a lift to Stephan's road
function advancement.onlyTheBrave(npc: Npc, user: User, quest: Quest)
	resistance.talk(npc, {
		"There you are. Gelimer has not given up on you, child. Only a few of his people know you exist, but that will not last.",
		"Our scientists want to arm you for that day. I hesitate. A weapon is only as dangerous as the hand that holds it, and power tempts every hand.",
	})
	if not npc:askAccept("Show me that you will carry it with care. Will you prove yourself to me?") then
		npc:sayOk("Then I cannot give you the weapon. Come back when you are willing.")
		return
	end
	if quest.state == xenon.kNotStarted and not quest:start() then
		npc:sayOk(notReady)
		return
	end
	advancement.sendToStephan(npc, user)
end

-- The road where Stephan sells his hat, offered while 23612 runs and 23615 is not done
function advancement.roadOpen(user: User): boolean
	return xenon.isXenon(user.job)
		and xenon.isStarted(user, xenon.quest.onlyTheBrave)
		and not xenon.isCompleted(user, xenon.quest.gettingCaught)
end

-- Stephan 2159421 is Npc.wz hidden, so only the private copy of the road shows him
function advancement.toMineRoad(user: User): never
	return user:createInstance(xenon.event.mineRoad, xenon.field.roadToTheMine)
end

function advancement.sendToStephan(npc: Npc, user: User)
	npc:sayNext(`Bring me a #b#t{xenon.item.blackWingsHat}##k. A man called #bStephan#k on the #b#m{xenon.field.roadToTheMine}##k sells his own uniform for the right price. Their base is close, so be careful.`)
	if npc:askYesNo(`Shall the Promessa drop you at the #m{xenon.field.roadToTheMine}#?`) then
		advancement.toMineRoad(user)
	end
	npc:sayOk("Then go on foot. The road starts east of Edelstein.")
end

-- 23612's end (q23612e, or Promathus): 3611 with the Captain Freedom medal and the Hexa Core Controller
function advancement.braveProven(npc: Npc, user: User, quest: Quest)
	resistance.talk(npc, {
		"That took longer than I expected. Is everything all right?",
		{ me = "(You tell him how the Black Wings nearly caught you.)" },
		"Right under their noses! Gelimer would be furious. That took nerve, child.",
	})
	if not npc:askYesNo("You have shown me your courage. Will you take what we prepared for you?\r\n\r\n#b(Accept the 3rd job advancement.)#k") then
		npc:sayOk("It will be here when you are ready.")
		return
	end
	if not advancement.advance(npc, user, quest, advancement.thirdJob) then
		return
	end
	npc:sayOk("I loaded what we know of the Black Wings into your memory banks. To their eyes, you should now pass for a stranger. Even to Gelimer's.")
end

-- 23616 Identity Crisis's end (q23616e, or Roo-D): 3612 with the Border Patrol medal and the Octa Core Controller
function advancement.identityCrisis(npc: Npc, user: User, quest: Quest)
	resistance.talk(npc, {
		"Why the serious face? I mean, more serious than usual?",
		{ me = "Roo-D, what if my memories never come back? What if I left everything behind for nothing?" },
		"Nothing? If you had stayed in that lab, Gelimer would have turned you against Edelstein! Leaving was the right call.",
		{ me = "I know. I don't regret it. But you and Beryl never think about your pasts. Why do I? Is something wrong with me?" },
		"Nothing's wrong with you! We're Xenoroids, but we're not copies. Wanting to know who you are just makes you more... you.",
	})
	if not npc:askYesNo("It might take years, but it's your choice to make. You're free now. Ready to take the next step?\r\n\r\n#b(Accept the 4th job advancement.)#k") then
		npc:sayOk("Okay! I'll be right here when you want to talk.")
		return
	end
	if not advancement.advance(npc, user, quest, advancement.fourthJob) then
		return
	end
	npc:sayNext("You did it! And don't forget, you've got friends here. Besties forever, okay?")
	npc:sayPrev("Thank you, Roo-D. I hope my choices help you as much as they help me.", { playerSpeaks = true })
end

-- 23615 Getting Caught?! (q23615s, or Stephan's resend): the solo fight in 931060030
function advancement.gettingCaught(npc: Npc, user: User, quest: Quest)
	resistance.talk(npc, {
		"Psst. A Watchman is coming up the road, and he checks every face.",
		{ me = "(If I run, he'll know something is wrong. Better to walk past like I belong here.)" },
	})
	if not npc:askYesNo("Hat on, chin up. Ready to walk past him?") then
		npc:sayOk("Then keep your head down and wait.")
		return
	end
	if quest.state == xenon.kNotStarted and not quest:start() then
		npc:sayOk("Not now. Too many eyes around.")
		return
	end
	user:createInstance(xenon.event.caught, xenon.field.caught)
end

-- Stephan 2159421 on the road copy: 23613 and 23614 through their acts, 23615 started, resent or completed
function advancement.stephan(npc: Npc, user: User)
	if not advancement.roadOpen(user) then
		npc:sayOk("Move along. This road is Black Wings business.")
		return
	end
	local hat1 = user:quest(xenon.quest.blackWingsHat1)
	if hat1.state == xenon.kNotStarted and hat1:canStart() then
		npc:sayNext("What are you doing here, bumpkin? There are to be no civilian trespassers near the mines while the Black Wings work.  Go back to the city before I report you to my superiors. Unless...")
		if not npc:askAccept("You seem the type to be loose with a coin purse. I could be persuaded to be so loose with my tongue, for a price. Come speak to me in secret if you're interested in making a deal...") then
			npc:sayOk("I won't force you to take a good deal. See how far you get without my services.")
			return
		end
		if not hat1:start() then
			return
		end
	end
	if hat1.state == xenon.kStarted then
		npc:sayNext("Very well, let us complete this transaction.")
		if not hat1:complete() then
			return
		end
	end
	local hat2 = user:quest(xenon.quest.blackWingsHat2)
	if hat2.state == xenon.kNotStarted and hat2:canStart() then
		resistance.talk(npc, {
			"As you can see by my uniform, I am a distinguished member of the Black Wings. If you were to purchase my hat, you might have a slim chance of slipping by our security measures. ",
			`Obviously there would be a rather hefty fee. The #b#t{xenon.item.blackWingsHat}##k is a symbol of our clandestine organization. It's worth quite a lot. `,
		})
		if not npc:askAccept("And I will certainly not miss a thing so simple and... free. Do not concern yourself with my business. A man must make ends meet, especially one with such refined tastes as myself.") then
			npc:sayOk("Do not waste my time. If you are not serious, I will find someone who is. ")
			return
		end
		if hat2:start() then
			npc:sayOk("The price is #b100,000 Mesos#k. There will be no negotiations. You may return and speak to me when you have my payment. ")
		end
		return
	end
	if hat2.state == xenon.kStarted then
		if user.money < xenon.hatPrice then
			npc:sayOk("If you do not have #b100,000 Mesos#k, you are wasting my valuable time.")
			return
		end
		if not user:canExchange({ [xenon.item.blackWingsHat] = 1 }) then
			npc:sayOk("Clear a slot in your #bEquip#k inventory, or where will you put my hat?")
			return
		end
		if not npc:askYesNo("Did you bring the 100,000 Mesos? Hand it over and let us be done with this.") then
			return
		end
		if not hat2:complete() then
			return
		end
		npc:sayNext("Put on the hat and you may make it into the mines. Though, in the end, I could not care less whether or not you succeed. Never speak of this to anyone.")
		npc:sayNextPrev("If you lose that, which I am sure you will somehow manage to do, you may return to me in secret. I would be glad to take some more of your money. Hehehe...")
		return
	end
	local caught = user:quest(xenon.quest.gettingCaught)
	if caught.state == xenon.kNotStarted and caught:canStart() then
		advancement.gettingCaught(npc, user, caught)
		return
	end
	if caught.state == xenon.kStarted then
		if caught:canComplete() then
			if caught:complete() then
				npc:sayOk("That was close. I'd better get back to #bPromathus#k.", { playerSpeaks = true })
			end
			return
		end
		npc:sayNext("You're back? The Watchman is still out there asking about you.")
		advancement.gettingCaught(npc, user, caught)
		return
	end
	npc:sayOk("Hehehe... Need something? Everything has a price around here.")
end

-- Promathus 2300002: starts 23612 at 60, lifts the user to Stephan, completes 23615 and 23612
function advancement.promathus(npc: Npc, user: User)
	local brave = user:quest(xenon.quest.onlyTheBrave)
	if brave.state == xenon.kCompleted and user.job == xenon.job.second then
		advancement.braveProven(npc, user, brave)
		return
	end
	if not xenon.isXenon(user.job) or brave.state == xenon.kCompleted then
		npc:sayOk("Curiosity is a fine thing, child. Responsibility is finer.")
		return
	end
	if brave.state == xenon.kNotStarted then
		if user.job == xenon.job.second and user.level >= xenon.level.thirdJob then
			advancement.onlyTheBrave(npc, user, brave)
			return
		end
		npc:sayOk(`Grow stronger first. Come back as a special agent of level {xenon.level.thirdJob}, and we will talk.`)
		return
	end
	local caught = user:quest(xenon.quest.gettingCaught)
	if caught.state == xenon.kStarted and caught:canComplete() then
		caught:complete()
	end
	if caught.state == xenon.kCompleted then
		advancement.braveProven(npc, user, brave)
		return
	end
	advancement.sendToStephan(npc, user)
end

-- Professor Dreamboat 2300001 (docterMoon): 23610 for a 3600 who skipped it, then 23611
function advancement.dreamboat(npc: Npc, user: User)
	if user.job == xenon.job.first and user.level >= xenon.level.secondJob then
		local orders = user:quest(xenon.quest.secretInstructions)
		if orders.state == xenon.kNotStarted and not orders:start() then
			npc:sayOk(notReady)
			return
		end
		if orders.state == xenon.kStarted and not orders:complete() then
			npc:sayOk(notReady)
			return
		end
		advancement.veritasFinest(npc, user, user:quest(xenon.quest.veritasFinest))
		return
	end
	if user.job == xenon.job.second and user.level >= xenon.level.thirdJob and not xenon.isCompleted(user, xenon.quest.onlyTheBrave) then
		npc:sayOk(`#p{xenon.npc.promathus}# has been asking for you. He's by the west wall.`)
		return
	end
	if user.job == xenon.job.third and user.level >= xenon.level.fourthJob and not xenon.isCompleted(user, xenon.quest.identityCrisis) then
		npc:sayOk(`You look troubled, agent. #p{xenon.npc.rooD}# always knows how to cheer people up.`)
		return
	end
	npc:sayOk("Welcome to Veritas. Mind the cables, and don't touch anything that glows.")
end

-- Roo-D 2300000 (luti): 23606 for anyone who missed it, 23608 after the 2nd job, then 23616
function advancement.rooD(npc: Npc, user: User)
	if not xenon.isXenon(user.job) or user.job == xenon.job.jr then
		npc:sayOk("Beep boop! Just kidding. Need something?")
		return
	end
	local supply = user:quest(xenon.quest.supplySystem)
	if supply.state ~= xenon.kCompleted then
		advancement.supplySystem(npc, user, supply)
		return
	end
	teach(user, xenon.skill.supplySurplus)
	local modal = user:quest(xenon.quest.modalShift)
	if modal.state ~= xenon.kCompleted and user.job ~= xenon.job.first and xenon.isCompleted(user, xenon.quest.veritasFinest) then
		advancement.modalShift(npc, user, modal)
		return
	end
	local crisis = user:quest(xenon.quest.identityCrisis)
	if user.job == xenon.job.third and user.level >= xenon.level.fourthJob then
		advancement.identityCrisis(npc, user, crisis)
		return
	end
	npc:sayOk("Beep boop! Just kidding. Need something?")
end

-- The Promessa 2300005 and Veritas portal fromMaple00: back where the user came from, or a town
function advancement.promessa(npc: Npc, user: User)
	local record = user:quest(xenon.quest.veritasReturn)
	local saved = tonumber(record:getEx("field"))
	local choices: { string } = {}
	local targets: { string } = {}
	if saved ~= nil then
		table.insert(choices, `#m{saved}# (where you came from)`)
		table.insert(targets, "saved")
	end
	table.insert(choices, `#m{xenon.field.edelstein}#`)
	table.insert(targets, "edelstein")
	table.insert(choices, `#m{xenon.field.aquarium}#`)
	table.insert(targets, "aquarium")
	if advancement.roadOpen(user) then
		table.insert(choices, `#m{xenon.field.roadToTheMine}# (Stephan)`)
		table.insert(targets, "road")
	end
	local target = targets[npc:askMenu("The Promessa is fueled and ready. Where to?", choices) + 1]
	if target == "saved" and saved ~= nil then
		user:warp(saved, tonumber(record:getEx("portal")))
	elseif target == "edelstein" then
		user:warp(xenon.field.edelstein, xenon.portal.edelsteinArrival)
	elseif target == "aquarium" then
		user:warp(xenon.field.aquarium, xenon.portal.aquariumToVeritas)
	elseif target == "road" then
		advancement.toMineRoad(user)
	end
end

return advancement
