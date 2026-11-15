--!strict
-- Checky's Mechanic line: the path 23013, Hidden Peace 23016, the engine 23027, the 2nd to 4th job missions and 23055
local resistance = require("lib/resistance")

local mechanic = {}

local kNotStarted = resistance.kNotStarted
local kStarted = resistance.kStarted
local kCompleted = resistance.kCompleted
local player = { playerSpeaks = true }

mechanic.row = resistance.classes[3500]

mechanic.quest = {
	secretMechAbility = 23016,
	strengtheningYourMech = 23027,
	newMechanicWeapon = 23055,
}

-- The 3500 gifts, the Magnum of each advancement and the 23027 Copper Engine
mechanic.item = {
	pistol = 1492000,
	magnum = 1352700,
	splitMagnum = 1352701,
	vitalMagnum = 1352702,
	eternalMagnum = 1352703,
	copperEngine = 1612000,
}

-- Invisible Citizen skills no Act gives: Mechanic Dash at 3500, Hidden Peace from 23016
mechanic.skill = {
	mechanicDash = 30001068,
	hiddenPeace = 30000227,
}
mechanic.skillLevel = 1

-- Quest.wz Say 23016: the Mech Disguise Swap Chip costs this many mesos
mechanic.huePrice = 1000000
-- QuestEx 23016 key the Hidden Peace cast reads the Mech's hue from
mechanic.hueKey = "hue"
-- The hues 23016 may pick; 0 is the client's no hue
mechanic.hueMin = 1
mechanic.hueMax = 359

function mechanic.isMechanic(job: number): boolean
	return resistance.classOf(job) == mechanic.row
end

-- The Magnums below the Eternal Magnum are unchangeable, so each new one replaces the worn one in place. Into the inventory only if that fails
function mechanic.wearMagnum(user: User, magnum: number)
	if not user:wearNewEquip(magnum) then
		user:exchange({ [magnum] = 1 })
	end
end

-- resistance.advance with room kept for the Magnum, then the Magnum worn
local function advance(npc: Npc, user: User, quest: Quest, job: number, medal: number, magnum: number, gifts: { [number]: number }?): boolean
	local room: { [number]: number } = { [medal] = 1, [magnum] = 1 }
	if gifts ~= nil then
		for item, count in gifts do
			room[item] = count
		end
	end
	if not user:canExchange(room) then
		npc:sayOk("Make some room in your inventory first. I have something for you.")
		return false
	end
	if not resistance.advance(npc, user, quest, job, medal, gifts) then
		return false
	end
	mechanic.wearMagnum(user, magnum)
	return true
end

-- Quest.wz Say 23013 start: Checky's true self and the Mechanic's ways
function mechanic.offerPath(npc: Npc, quest: Quest): boolean
	return resistance.offer(npc, quest, {
		"You have been patient. I am the job instructor for the Mechanic, the secret Resistance's secret weapon. Now, before you can say anything, don't ask me to remove my mask. This is who I really am: cute and cuddly! It is the perfect way to catch the Black Wings off guard. And...don't mind the gun.",
		"When you think of Pirates, you probably think of swashbuckling melee or gun fighters. Well, we're a little different. You see, as #bMechanics#k, our specialty is handling machines. Powerful ones.",
		"One of those machines is a gun. So while Mechanics are #bessentially Gun Slingers#k, we've also invented and utilized #bmore advanced technology to give us an edge in battle#k.",
		"We've modified our guns, so they shoot lasers instead of bullets. We've also invented robots that can perform various tasks. We have robots you can ride, robots you can summon to attack enemies or protect allies, you name it. One of our greatest strengths is #bthe variety of attacks#k we possess.",
	}, "Some criticize us for our dependence on machines, but what does that matter? What's important is for us to fight the Black Wings. If you want to join us, I'll turn you into a Mechanic. All you have to do is hit Accept.", "Not good with machines, eh? Well, it takes time. It's worth it, too, I tell you. But if you're interested in a different class, go talk to #p2151001# or #p2151002# about Battle Mages and Wild Hunters.")
end

-- The end of 23013 (q23013e): 3500, AP to DEX, the pistol, the Magnum, the medal and Mechanic Dash
function mechanic.finishPath(npc: Npc, user: User, quest: Quest)
	if user.job ~= resistance.job.citizen then
		npc:sayOk("You have already chosen your path.")
		return
	end
	if not npc:askYesNo("You didn't accept just to appease me, did you? Mechanics are powerful, but controlling them is kind of difficult. You'll have to quickly and smoothly control several different robots at once. Do you think you can handle it?") then
		npc:sayOk("Take your time. Come back when you have made up your mind.")
		return
	end
	local gifts = { [mechanic.item.pistol] = 1 }
	if not advance(npc, user, quest, mechanic.row.firstJob, resistance.medal.beginner, mechanic.item.magnum, gifts) then
		return
	end
	user:resetAp("dex")
	user:teachSkill(mechanic.skill.mechanicDash, mechanic.skillLevel)
	npc:sayNext("From now on, you are a #bMechanic#k of the Resistance. I've fitted you with a #bMagnum#k already. Take this pistol, equip it, and wear the medal with pride.")
	npc:sayNextPrev("Psst. I've been tinkering with a little secret for your Mech. Talk to me again when you want to hear about it.")
end

-- The start of 23016 (q23016s): the chip for 1,000,000 mesos, a random hue and Hidden Peace
function mechanic.secretMechAbility(npc: Npc, user: User, quest: Quest)
	if quest.state == kNotStarted then
		resistance.talk(npc, {
			"Hey #h #, keep this a secret from the Resistance but I found a way to enhance Mechs.",
			"All you have to do is... \r\nHEY! Where did that manual go?!",
		})
		if not npc:askAccept("I swear, I put it RIGHT HERE!") then
			npc:sayOk("Where is it? WHERE IS IT?! Just give me a minute...")
			return
		end
	end
	resistance.talk(npc, {
		"Found it! I was so busy tinkering with these Mechs that I lost track of it for a moment, that's all.",
		"So here's the deal... I've discovered how to change the color of your Mech!",
		"Not only that, but your Mech will be more powerful while disguised in its new color! That'll make it even easier to push those Black Wings back where they belong.",
		"There's just one small issue. I need something called a #bMech Disguise Swap Chip#k to make the whole thing work. They're extremely rare and cost a whooping #e#r1,000,000 mesos#k#n. Also, I haven't quite stabilized the process yet, so your Mech's new color will be...random.",
		"But I'm ready to begin the process once you bring me 1,000,000 mesos to reimburse me for the chip I bought.",
		"That's right. I already purchased a chip for you. I'm such a nice guy, aren't I? All you have to do is bring me the mesos.",
	})
	if not npc:askYesNo("Well, that's all I wanted to say. You ready to change your Mech's color now?") then
		npc:sayOk("No rush. The chip isn't going anywhere. Come back when you're ready.")
		return
	end
	if user.money < mechanic.huePrice then
		npc:sayOk("Hold on, you don't have enough! Bring me the #e#r1,000,000 mesos#k#n for the chip first, then we'll talk.")
		return
	end
	if quest.state == kNotStarted and not quest:start() then
		return
	end
	if not user:exchange({}, -mechanic.huePrice) then
		quest:forfeit()
		npc:sayOk("Hold on, you don't have enough! Bring me the #e#r1,000,000 mesos#k#n for the chip first, then we'll talk.")
		return
	end
	quest:setEx(mechanic.hueKey, tostring(math.random(mechanic.hueMin, mechanic.hueMax)))
	user:teachSkill(mechanic.skill.hiddenPeace, mechanic.skillLevel)
	resistance.startAndComplete(quest)
	npc:sayOk("Done! Your Mech has its new color. Switch on #bHidden Peace#k and it'll show, and your Mech will hit harder while it's disguised. Not bad, huh?")
end

-- The end of 23027 (q23027e): the Copper Engine for the Mech, which no Act gives
function mechanic.finishEngine(npc: Npc, user: User, quest: Quest)
	local engine = { [mechanic.item.copperEngine] = 1 }
	if not user:canExchange(engine) then
		npc:sayOk("Make some room in your Equip inventory first. I have something for you.")
		return
	end
	npc:sayNext(`Here's my trick: a #b#t{mechanic.item.copperEngine}##k. Put it in your Mech and it'll run harder than ever.`)
	if not quest:complete() or quest.state ~= kCompleted then
		npc:sayOk("Let's talk about this later.")
		return
	end
	user:exchange(engine)
	npc:sayOk("That's just the start. Gather other parts as well, and your Mech will make you even more powerful.")
end

-- Quest.wz Say 23027 start, when Checky is clicked before the bulb: the engine at once
local function strengtheningYourMech(npc: Npc, user: User, quest: Quest)
	if quest.state == kNotStarted then
		npc:sayNext("Whoa, #h #! Lv. 50 already, eh? You're well on your way to pulverizing the Black Wings.")
		if not npc:askAccept("But you're not quite ready to face them yet. Let me teach you a Mechanic trick that'll make you stronger. Interested?") then
			npc:sayOk("Think about it, #h #. Just think about it.")
			return
		end
		if not quest:start() then
			return
		end
	end
	mechanic.finishEngine(npc, user, quest)
end

-- The end of 23025 (q23025e): the Black Wings Report buys the 2nd job and the Split Magnum
function mechanic.finishSecondJob(npc: Npc, user: User, quest: Quest)
	local report = mechanic.row.report
	if not user:hasItem(report) then
		npc:sayOk(`Hm, you haven't completed the mission. When you go to the #b#m{resistance.field.airField}##k, you'll see a member of the Black Wings carrying a report from the outside world. Eliminate him and take the #breport#k.`)
		return
	end
	npc:sayNext("You got the report! And you got some payback on Schiller too, I bet. Ha! Not bad for someone who used to be scared of my bear suit.")
	if not npc:askYesNo("You've proven yourself in a real fight against the Black Wings. Ready to become stronger?") then
		npc:sayOk("Come back when you're ready.")
		return
	end
	local gifts = { [report] = -1 }
	if not advance(npc, user, quest, mechanic.row.secondJob, resistance.medal.intermediate, mechanic.item.splitMagnum, gifts) then
		return
	end
	npc:sayOk(`There. Your Mech has new tricks now, and I've fitted you with a #b#t{mechanic.item.splitMagnum}##k to go with them. Don't let it go to your head, though. The Black Wings are only getting started.`)
end

-- The end of 23035 (q23035e): the Energy Conducting Device destroyed, the 3rd job and the Vital Magnum
function mechanic.finishThirdJob(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		npc:sayOk(`You haven't destroyed the #r#o{resistance.mob.energyConductingDevice}##k yet? As I expected, it isn't easy. First, look for ways to disguise yourself as a Black Wing.`)
		return
	end
	npc:sayNext(`You destroyed the #o{resistance.mob.energyConductingDevice}#! The town's energy problems should ease up now. I knew you could do it.`)
	if not npc:askYesNo("You've proven yourself capable of handling stronger machines. Shall I upgrade you?") then
		npc:sayOk("Come back when you're ready.")
		return
	end
	if not advance(npc, user, quest, mechanic.row.thirdJob, resistance.medal.graduate, mechanic.item.vitalMagnum) then
		return
	end
	npc:sayOk(`You're one of the best Mechanics in the Resistance now. I've fitted you with a #b#t{mechanic.item.vitalMagnum}##k. Keep it up.`)
end

-- The end of 23051 (q23051e) at the jailed Checky: the generator is gone, the Hideout Return Scroll takes both home
function mechanic.finishNewWeapon(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		npc:sayOk(`Have you not destroyed the #r#o{resistance.mob.poisonGasGenerator}##k yet? It's extremely powerful, so thoroughly prepare yourself. I should have brought more antidotes and potions!`)
		return
	end
	npc:sayNext("Did you destroy the Black Wings' new weapon? Nice work. I'm proud to have you in the Resistance.")
	if not npc:askYesNo(`But it's too early to celebrate. #p{resistance.npc.gelimer}# will show up with his goons when he hears the news. Let's get out of here via the Underground Base Hideout Return Scroll. On my count. One... two... three!`) then
		npc:sayOk("Hurry! We don't have much time.")
		return
	end
	if not quest:complete() then
		return
	end
	if user:hasItem(resistance.item.keyCard) then
		user:exchange({ [resistance.item.keyCard] = -1 })
	end
	user:warp(resistance.field.secretPlaza)
end

-- The start of 23054 (q23054s): Checky's last lesson, the 4th job
function mechanic.surpass(npc: Npc, user: User, quest: Quest)
	resistance.talk(npc, {
		"Welcome, #h #. You're quite the hero. Look around at this beautiful town. It's worth fighting for... worth dying for... don't you think?",
		{ me = "Are you feeling better?" },
		"Yes. I'm completely back to my old self. There is still one problem though...",
		{ me = "What?! Are the Black Wings planning something?" },
	})
	if not npc:askYesNo("No, the problem is... you! You've become too strong. I'm supposed to be your teacher but you've accomplished something I couldn't do. So I want to give you a more difficult mission! You game?") then
		npc:sayOk("Hah! Scared of a little mission? Talk to me when you're ready.")
		return
	end
	if not resistance.advance(npc, user, quest, mechanic.row.fourthJob, resistance.medal.superior) then
		return
	end
	npc:sayNext("I've also given you some skills that I know of but haven't mastered yet. I have a hunch that you'll be able to master them. After all, you're like the Resistance's hero now.")
	npc:sayNextPrev("Could this be my last lesson with you? Nah, can't be. You may be stronger, but I'm still smarter. Oh, and talk to me again. I built something for you while I was recovering.")
end

-- The start of 23055 (q23055s): no end demand, so the Eternal Magnum comes with the start and the end, worn over the unchangeable Vital Magnum
function mechanic.newMechanicWeapon(npc: Npc, user: User, quest: Quest)
	local weapon = { [mechanic.item.eternalMagnum] = 1 }
	if not user:canExchange(weapon) then
		npc:sayOk("I have a gift for you, but your Equip inventory is full. Make some room first and talk to me again.")
		return
	end
	npc:sayNext("You've surpassed even my skills as a Mechanic, so you deserve my finest work.")
	resistance.startAndComplete(quest)
	if quest.state ~= kCompleted then
		return
	end
	mechanic.wearMagnum(user, mechanic.item.eternalMagnum)
	npc:sayOk(`There, I've fitted you with the #b#t{mechanic.item.eternalMagnum}##k. Use it to drive the Black Wings out of Edelstein for good.`)
end

-- Quest.wz Say 23022 end and 23025 start: the airship mission
local function secondJobMission(npc: Npc, user: User): boolean
	local row = mechanic.row
	local call = user:quest(row.secondJobCall)
	if call.state == kStarted then
		if not npc:askAccept("It's been a while. I've been busy...handing out fliers. Why do kids love teddy bears so much? Seriously, it's like an obsession. It's unnatural.. Anyway, we don't have time to chat. I have a challenging mission for you. Interested?") then
			npc:sayOk("Mechanics don't back down from a challenge. Come back when you remember that.")
			return true
		end
		if not call:complete() then
			return true
		end
		npc:sayNext("You'll never get another chance like this one. Seize whatever you can whenever you can! Now, here are the details about the mission.")
	end
	local mission = user:quest(row.secondJobQuest)
	if mission.state == kNotStarted and mission:canStart() then
		if resistance.offer(npc, mission, {
			"Are you ready to dive into the mission? The mission requires you to #bdefeat the Black Wings and steal a report#k that contains information gathered from the outside world.",
			"It may be harder than you think. The Black Wings increase security for important information. The member of the Black Wings who delivers the information is pretty powerful, too. But remember, without this information, the Resistance is blind.",
		}, "You have been getting stronger day by day, so you shouldn't have trouble pulling this off. But have no doubt, this task will be difficult. Are you sure you're up for this?", "How can you decline this task? Think about why you joined the Resistance in the first place...") then
			npc:sayNext(`Good. Head to the Air Field. A member of the Black Wings should have arrived at the #b#m{resistance.field.airField}##k by now. Defeat him and get that report.`)
			npc:sayNextPrev("You'll see a...friendly face, haha. You won't be disappointed. I promise. Just remember to fight with style, with a dash of grudge. Good luck!")
		end
		return true
	end
	if mission.state == kStarted then
		mechanic.finishSecondJob(npc, user, mission)
		return true
	end
	return false
end

-- Quest.wz Say 23032 end and 23035 start: the Power Plant mission
local function thirdJobMission(npc: Npc, user: User): boolean
	local row = mechanic.row
	local call = user:quest(row.thirdJobCall)
	if call.state == kStarted then
		npc:sayNext("Why do you think people are so interested in my bear fur? I'm not even a real monster... \r\n(LV. ??? Drop Items: Bear Fur) \r\nThey think it's a costume, but it's NOT. This is really my skin!")
		if not npc:askAccept("But I didn't call you here to complain. You have been assigned a new mission, a difficult one from the looks of it. You up for it?") then
			npc:sayOk("Take a breath. Then come back.")
			return true
		end
		if not call:complete() then
			return true
		end
		npc:sayNext("Before I explain the mission, please prepare everything you need. This mission requires that you leave Edelstein and head to the #bPower Plant that the Black Wings use as their base#k.")
	end
	local mission = user:quest(row.thirdJobQuest)
	local device = `#o{resistance.mob.energyConductingDevice}#`
	if mission.state == kNotStarted and mission:canStart() then
		if resistance.offer(npc, mission, {
			"Okay, ready now? This mission is...complicated. You know the Power Plant and the Mine outside town? They rightfully belong to the citizens of Edelstein, but the Black Wings have taken them as their own. We can't even enter anymore.",
			"No one knew what the Black Wings were up to. Now it's too late. They've blocked access to the Power Plant, and re-directed the energy there. It wasn't until the random blackouts started that we realized what was going on.",
			`The Black Wings have built a huge #r{device}#k at the Power Plant to transfer the town's energy elsewhere. I don't know why, but I'm sure it's not for a good cause.`,
			`I'm sure you can piece together your mission. Head to the #bPower Room at the Power Plant#k and destroy the {device}. You won't have much time to destroy it and you won't get any back-up support. Do you know why?`,
			"Because the Power Plant is essential for the livelihood of Edelstein. So we must minimize the chance of it getting damaged. Furthermore, if the Power Plant were to explode, it would wipe out all of Edelstein, too...",
			"Yes, the Black Wings knew what they were doing. They're holding us hostage with our own Power Plant. They'll blow up the town if we don't do exactly as they say. That's why the council president had no choice but to give the Black Wings full control of Edelstein.",
		}, "This mission is one of the most difficult you will ever receive as a member of the Resistance, so back out now if you don't think you can do it. The well-being of the entire town is on your shoulders. What do you say?", "Remember why the Resistance was created and look within you for the courage to do this mission...") then
			npc:sayNext(`Now, the Power Plant will be crawling with Black Wings. It will not be easy to infiltrate, but you must find a way. I believe #p{resistance.npc.stephan}# may be able to help you. Try to find a way to #bdisguise yourself as a Black Wing.#k`)
			npc:sayNextPrev(`#bDisguise yourself as a Black Wing to gain access to the Power Room and destroy the {device}, all with a limited amount of time.#k It is as difficult as it sounds, but I believe in you. I await your return.`)
		end
		return true
	end
	if mission.state == kStarted then
		mechanic.finishThirdJob(npc, user, mission)
		return true
	end
	return false
end

local function fourthJob(npc: Npc, user: User): boolean
	local row = mechanic.row
	local surpass = user:quest(row.surpassQuest)
	if surpass.state == kNotStarted and surpass:canStart() then
		mechanic.surpass(npc, user, surpass)
		return true
	end
	if resistance.isStarted(user, row.fourthJobCall) or resistance.isStarted(user, row.rescueQuest) then
		npc:sayOk(`#b(Checky's spot is empty. Something must have happened. #p{resistance.npc.claudine}# may know more.)#k`, player)
		return true
	end
	local weapon = user:quest(mechanic.quest.newMechanicWeapon)
	if weapon.state == kStarted or (weapon.state == kNotStarted and weapon:canStart()) then
		mechanic.newMechanicWeapon(npc, user, weapon)
		return true
	end
	return false
end

-- The next call the Headmaster holds for this job, when the client has not started it yet
local function pointToFerdi(npc: Npc, user: User): boolean
	local row = mechanic.row
	local due = (user.job == row.firstJob and user:questState(row.secondJobCall) == kNotStarted and user.level >= 30)
		or (user.job == row.secondJob and user:questState(row.thirdJobCall) == kNotStarted and user.level >= 60)
		or (user.job == row.thirdJob and user:questState(row.fourthJobCall) == kNotStarted and user.level >= 100)
	if due then
		npc:sayOk(`The Headmaster has been looking for you. Go see #b#p{resistance.npc.ferdi}##k in #m{resistance.field.edelstein}#.`)
	end
	return due
end

-- The Mech quests the bulb would start: the engine at 50, then the hue when not bought yet
local function mechQuests(npc: Npc, user: User): boolean
	local engine = user:quest(mechanic.quest.strengtheningYourMech)
	if engine.state == kStarted or (engine.state == kNotStarted and engine:canStart()) then
		strengtheningYourMech(npc, user, engine)
		return true
	end
	local hue = user:quest(mechanic.quest.secretMechAbility)
	if hue.state == kStarted or (hue.state == kNotStarted and hue:canStart()) then
		mechanic.secretMechAbility(npc, user, hue)
		return true
	end
	return false
end

-- Checky (2151004, Npc.wz script cheki) without the bulb: every quest of the Mechanic line he owns
function mechanic.checky(npc: Npc, user: User)
	local row = mechanic.row
	if user.job == resistance.job.citizen then
		local path = user:quest(row.pathQuest)
		if path.state == kStarted or path.state == kCompleted then
			mechanic.finishPath(npc, user, path)
			return
		end
		if path.state == kNotStarted and path:canStart() then
			if mechanic.offerPath(npc, path) then
				mechanic.finishPath(npc, user, path)
			end
			return
		end
		if resistance.otherPathStarted(user, row.pathQuest) then
			npc:sayOk("You have already chosen another path. If you change your mind, forfeit it in your Quest Window and come see me.")
			return
		end
		npc:sayOk("Come back once you're a member of the Resistance and at least #bLv. 10#k. Then we'll talk about machines.")
		return
	end
	if not mechanic.isMechanic(user.job) then
		npc:sayOk("Are you still wondering what kind of face is beneath this mask?")
		return
	end
	if secondJobMission(npc, user) or thirdJobMission(npc, user) or fourthJob(npc, user) then
		return
	end
	if mechQuests(npc, user) or pointToFerdi(npc, user) then
		return
	end
	npc:sayOk("Keep your Mech oiled and your Magnum loaded. The Black Wings won't wait for you to tune up.")
end

-- Checky in Gelimer's jail (2159112): 23045 ends here, 23051 starts and ends here
function mechanic.jailedChecky(npc: Npc, user: User)
	local row = mechanic.row
	local rescue = user:quest(row.rescueQuest)
	if rescue.state == kStarted then
		if not rescue:canComplete() then
			npc:sayOk(`Cough, cough! Is someone there? You need the #b#t{row.returnScroll}##k to get us out of here. Did you lose it?`)
			return
		end
		npc:sayNext(`#b(It's hard to tell whether he's awake or unconscious because of the bear suit. Just as you prepare to remove the mask, #p{row.instructor}# flinches, waking up.)#k`, player)
		npc:sayNextPrev("Is that you, #h #? It is really? Oh, I'm so glad to see you.")
		if not rescue:complete() then
			return
		end
		npc:sayNext("Cough, cough! I can't stop coughing. I think I'll be okay if I just rest for a minute...")
	end
	local weapon = user:quest(row.weaponQuest)
	local generator = `#o{resistance.mob.poisonGasGenerator}#`
	if weapon.state == kNotStarted and weapon:canStart() then
		if resistance.offer(npc, weapon, {
			`My hands have stopped trembling. I think I can explain what happened now. Initially, my goal was just to interrupt the development of the weapon, but when I got there, the weapon was already done. It was a #r{generator}#k that looked extremely dangerous.`,
			"It hadn't been fully tested, but I wanted to stop it from being delivered, so I tried to destroy it...alone. And, well, I failed. The poison gas was potent. And that's how I ended up caged, as you saw.",
		}, `We can get out of here easily with the #t{row.returnScroll}# you have, but we can't in good conscience leave. The poison gas in that device could wipe out all of Edelstein in an instant! We HAVE to destroy that weapon before we leave.`, "Poison gas is a weapon of mass destruction. It doesn't take long to wipe out a region, let alone a town. I've seen it with my own eyes. Think it over before you make your decision.") then
			npc:sayNext("To tell you the truth, I think you have about a 30% chance of destroying the new weapon. It uses massive amounts of poison that humans can't endure. But I won't stop you from trying. You were the most outstanding student I've ever had, and I actually believe you might be able to do this.")
			npc:sayNextPrev("The new weapon is on the other side of #bthat door#k. You must destroy it before they use it for some vile purpose!")
		end
		return
	end
	if weapon.state == kStarted then
		mechanic.finishNewWeapon(npc, user, weapon)
		return
	end
	npc:sayOk("Cough, cough! Get me out of here before Gelimer comes back...")
end

return mechanic
