--!strict
-- Brighton's Battle Mage line: the path 23011, the 2nd to 4th job missions and Gelimer's jail
local resistance = require("lib/resistance")

local battleMage = {}

local kNotStarted = resistance.kNotStarted
local kStarted = resistance.kStarted
local player = { playerSpeaks = true }

battleMage.row = resistance.classes[3200]

-- The 3200 gift: Beginner Magician's Staff
battleMage.item = {
	staff = 1382100,
}

function battleMage.isBattleMage(job: number): boolean
	return resistance.classOf(job) == battleMage.row
end

-- Quest.wz Say 23011 start: Brighton's true self and the Battle Mage's ways
function battleMage.offerPath(npc: Npc, quest: Quest): boolean
	return resistance.offer(npc, quest, {
		"It is good to see you here. Allow me to reintroduce myself. I am #p2151001#, Magician instructor of the Resistance. It has been...difficult for me, playing a role that has no semblance of my own personality. Think of it! A Battle Mage who sweeps the streets? Ridiculous! But we must all make sacrifices for our cause.",
		"Now, you are probably accustomed to Magicians who elegantly cast spells from a distance, but #bBattle Mages#k are...different.",
		"Battle Mages are Magicians who like to get right up into the heat of battle and fight with #bquick, consecutive magic attacks#k. We are #bmuch better able to defend ourselves than regular Magicians, too.#k",
		"So yes, we use magic, but we're more like Warriors than Magicians, really. We have an arsenal of #bsecondary magic skills, but they're for attacking#k. We stand on the front line, risking neck and limb to block enemies from getting through. We are fighter Magicians and we are vital to the Resistance.",
	}, "Some accuse us of being unconventional, but who cares? The results are what's important, and if our unique set of skills help drive the Black Wings out of Edelstein, no one has a right to complain. So, will you join our ranks? Let me know, now or later, once you've made up your mind.", "Perhaps you can't visualize yourself as a Battle Mage. No matter. I am sure there is another job that will suit your personality. Talk to #p2151002#.")
end

-- The end of 23011 (q23011e): 3200, AP to INT, the staff and the medal
function battleMage.finishPath(npc: Npc, user: User, quest: Quest)
	if user.job ~= resistance.job.citizen then
		npc:sayOk("You have already chosen your path.")
		return
	end
	if not npc:askYesNo("Let me warn you now that being a Battle Mage is far from easy. Short range and complicated controls are but a few of the difficulties we face. Are you sure you want to embark on the path of a Battle Mage?") then
		npc:sayOk("Take your time. Come back when you have made up your mind.")
		return
	end
	local gifts = { [battleMage.item.staff] = 1 }
	if not resistance.advance(npc, user, quest, battleMage.row.firstJob, resistance.medal.beginner, gifts) then
		return
	end
	user:resetAp("int")
	npc:sayOk("From now on, you are a #bBattle Mage#k of the Resistance. Take this staff and wear the medal with pride.")
end

-- The end of 23023 (q23023e): the Black Wings Report buys the 2nd job
function battleMage.finishSecondJob(npc: Npc, user: User, quest: Quest)
	local report = battleMage.row.report
	if not user:hasItem(report) then
		npc:sayOk(`Hm, you haven't completed the mission. When you go to the #b#m{resistance.field.airField}##k, you'll see a member of the Black Wings carrying a report from the outside world. Eliminate him and take the #breport#k.`)
		return
	end
	npc:sayNext("You have the report. Good work.")
	if not npc:askYesNo("You held your own against the Black Wings. Ready to become stronger?") then
		npc:sayOk("Come back when you're ready.")
		return
	end
	if not resistance.advance(npc, user, quest, battleMage.row.secondJob, resistance.medal.intermediate, { [report] = -1 }) then
		return
	end
	npc:sayOk("Done. Your new skills will serve you well on the front line. Don't get careless.")
end

-- The end of 23033 (q23033e): the Energy Conducting Device destroyed, the 3rd job
function battleMage.finishThirdJob(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		npc:sayOk(`You haven't destroyed the #r#o{resistance.mob.energyConductingDevice}##k yet? As I expected, it isn't easy. First, look for ways to disguise yourself as a Black Wing.`)
		return
	end
	npc:sayNext(`You destroyed the #o{resistance.mob.energyConductingDevice}#. Good. The town can breathe a little easier now.`)
	if not npc:askYesNo("You've earned stronger magic. Shall I teach it to you?") then
		npc:sayOk("Come back when you're ready.")
		return
	end
	if not resistance.advance(npc, user, quest, battleMage.row.thirdJob, resistance.medal.graduate) then
		return
	end
	npc:sayOk("That's it. Few in the Resistance can match you now. Keep at it.")
end

-- The end of 23049 (q23049e) at the jailed Brighton: the generator is gone, the Hideout Return Scroll takes both home
function battleMage.finishNewWeapon(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		npc:sayOk(`Have you not destroyed the #r#o{resistance.mob.poisonGasGenerator}##k yet? It's extremely powerful, so thoroughly prepare yourself. Grrr, I should have brought more antidotes and potions!`)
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

-- The start of 23052 (q23052s): Brighton's last lesson, the 4th job
function battleMage.surpass(npc: Npc, user: User, quest: Quest)
	resistance.talk(npc, {
		"Welcome, #h #. You're quite the hero. Look around at this beautiful town. It's worth fighting for... worth dying for... don't you think?",
		{ me = "Are you feeling better?" },
		"Yes. I'm completely back to my old self. There is still one problem though...",
		{ me = "What?! Are the Black Wings planning something?" },
	})
	if not npc:askYesNo("No, the problem is... you! You've become too strong. I'm supposed to be your teacher but you've accomplished something I couldn't do. So I want to give you a more difficult mission! You game?") then
		npc:sayOk("Not ready? Fine. Talk to me when you are.")
		return
	end
	if not resistance.advance(npc, user, quest, battleMage.row.fourthJob, resistance.medal.superior) then
		return
	end
	npc:sayNext("I've also given you some skills that I know of but haven't mastered yet. I have a hunch that you'll be able to master them. After all, you're like the Resistance's hero now.")
	npc:sayNextPrev("Could this be my last lesson with you? Nah, can't be. You may be stronger, but I'm still smarter. I'm sure there's plenty more you can learn from me. So I'll see you at your next lesson...whenever that is...")
end

-- Quest.wz Say 23020 end and 23023 start: the airship mission
local function secondJobMission(npc: Npc, user: User): boolean
	local row = battleMage.row
	local call = user:quest(row.secondJobCall)
	if call.state == kStarted then
		if not npc:askAccept("Welcome, student. Finally, after all day sweeping the streets, smiling like a moron, I get to assign a more exciting and difficult task. Looks like I've got something tough lined up for you. Feel free to run off and hide if you don't think you can handle it, ha!") then
			npc:sayOk("Hmph. Come back when you're ready to fight.")
			return true
		end
		if call:complete() then
			npc:sayOk("Haha. Of course a Battle Mage would be eager to fight. Talk to me again for details about the mission.")
		end
		return true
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
		battleMage.finishSecondJob(npc, user, mission)
		return true
	end
	return false
end

-- Quest.wz Say 23030 end and 23033 start: the Power Plant mission
local function thirdJobMission(npc: Npc, user: User): boolean
	local row = battleMage.row
	local call = user:quest(row.thirdJobCall)
	if call.state == kStarted then
		npc:sayNext("#h #! How you've grown! No wonder the children in town look up to you. You're their role model you know. In any case...")
		if not npc:askAccept("You didn't come just to chat with me now, did you? Haha. I have a new mission to give you. It's a toughie, but I have confidence in you. You ready?") then
			npc:sayOk("Fine. Come back when you're ready.")
			return true
		end
		if not call:complete() then
			return true
		end
		npc:sayNext("I'll tell you more about the mission in a bit, but here are the basics. You have to leave Edelstein and head to the #bPower Plant the Black Wings use as their base#k, so make sure you have everything prepared.")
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
		battleMage.finishThirdJob(npc, user, mission)
		return true
	end
	return false
end

local function fourthJob(npc: Npc, user: User): boolean
	local row = battleMage.row
	local surpass = user:quest(row.surpassQuest)
	if surpass.state == kNotStarted and surpass:canStart() then
		battleMage.surpass(npc, user, surpass)
		return true
	end
	if resistance.isStarted(user, row.fourthJobCall) or resistance.isStarted(user, row.rescueQuest) then
		npc:sayOk(`#b(Brighton's spot is empty. Something must have happened. #p{resistance.npc.claudine}# may know more.)#k`, player)
		return true
	end
	return false
end

-- The next call the Headmaster holds for this job, when the client has not started it yet
local function pointToFerdi(npc: Npc, user: User): boolean
	local row = battleMage.row
	local due = (user.job == row.firstJob and user:questState(row.secondJobCall) == kNotStarted and user.level >= 30)
		or (user.job == row.secondJob and user:questState(row.thirdJobCall) == kNotStarted and user.level >= 60)
		or (user.job == row.thirdJob and user:questState(row.fourthJobCall) == kNotStarted and user.level >= 100)
	if due then
		npc:sayOk(`The Headmaster has been looking for you. Go see #b#p{resistance.npc.ferdi}##k in #m{resistance.field.edelstein}#.`)
	end
	return due
end

-- Brighton (2151001, Npc.wz script henrite) without the bulb: every quest of the Battle Mage line he owns
function battleMage.brighton(npc: Npc, user: User)
	local row = battleMage.row
	if user.job == resistance.job.citizen then
		local path = user:quest(row.pathQuest)
		if path.state == kStarted or path.state == resistance.kCompleted then
			battleMage.finishPath(npc, user, path)
			return
		end
		if path.state == kNotStarted and path:canStart() then
			if battleMage.offerPath(npc, path) then
				battleMage.finishPath(npc, user, path)
			end
			return
		end
		if resistance.otherPathStarted(user, row.pathQuest) then
			npc:sayOk("You have already chosen another path. If you change your mind, forfeit it in your Quest Window and come see me.")
			return
		end
		npc:sayOk("Come back once you're a member of the Resistance and at least #bLv. 10#k.")
		return
	end
	if not battleMage.isBattleMage(user.job) then
		npc:sayOk("Well... I'm not really that good with words, you see... I'm not the best person to hang around with.")
		return
	end
	if secondJobMission(npc, user) or thirdJobMission(npc, user) or fourthJob(npc, user) or pointToFerdi(npc, user) then
		return
	end
	npc:sayOk("I have nothing for you right now. Keep training.")
end

-- Brighton in Gelimer's jail (2159110): 23043 ends here, 23049 starts and ends here
function battleMage.jailedBrighton(npc: Npc, user: User)
	local row = battleMage.row
	local rescue = user:quest(row.rescueQuest)
	if rescue.state == kStarted then
		if not rescue:canComplete() then
			npc:sayOk(`Who's there? You need the #b#t{row.returnScroll}##k to get us out of here. Did you lose it?`)
			return
		end
		npc:sayNext("I must be dreaming to think I'd see a friendly face in a cesspit like this. Someone pinch me and wake me up.\r\n(You shrug and pinch him.)\r\nOuch! #h #? Is it really you? I have never been so glad to see you in my life!")
		if not rescue:complete() then
			return
		end
		npc:sayNext("Cough, cough! Huff, huff! W-wait a minute. Let me catch my breath.")
	end
	local weapon = user:quest(row.weaponQuest)
	local generator = `#o{resistance.mob.poisonGasGenerator}#`
	if weapon.state == kNotStarted and weapon:canStart() then
		if resistance.offer(npc, weapon, {
			`Ah, much better. I'm ready to explain now. Initially, my goal was just to interrupt the development of the weapon, but when I got there, the weapon was already done. It was a #r{generator}#k that looked extremely dangerous.`,
			"It hadn't been fully tested, but I wanted to stop it from being delivered, so I tried to destroy it...alone. And, well, I failed. The poison gas was potent. And that's how I ended up caged, as you saw.",
		}, `We can get out of here easily with the #t{row.returnScroll}# you have, but we can't in good conscience leave. The poison gas in that device could wipe out all of Edelstein in an instant! We HAVE to destroy that weapon before we leave.`, "Poison is dangerous because it can target a large population at once. The Black Wings can point that thing toward Edelstein at their whim. Please, think it over!") then
			npc:sayNext("Honestly, I don't know if you'll be able to pull it off. I'm not sure if a human can endure the powerful poison gas, but you and I are the only ones here, so I guess I have to trust you. Besides, I think you've got what it takes. I hope.")
			npc:sayNextPrev("The new weapon is on the other side of #bthat door#k. They might want to test the weapon on us... You must destroy it before the weapon kills us!")
		end
		return
	end
	if weapon.state == kStarted then
		battleMage.finishNewWeapon(npc, user, weapon)
		return
	end
	npc:sayOk("Cough... Let's not stay here any longer than we must.")
end

return battleMage
