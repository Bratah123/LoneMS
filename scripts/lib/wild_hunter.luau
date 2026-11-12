--!strict
-- Belle's Wild Hunter line: the path 23012, the jaguar 23015, the 2nd to 4th job missions and the habitat
local resistance = require("lib/resistance")

local wildHunter = {}

local kNotStarted = resistance.kNotStarted
local kStarted = resistance.kStarted
local player = { playerSpeaks = true }

wildHunter.row = resistance.classes[3300]

wildHunter.quest = {
	tamingAJaguar = 23015,
}

wildHunter.item = {
	crossbow = 1462092,
	bolt = 2061000,
}

-- The 3300 gifts: Beginner Crossbowman's Crossbow and a stack of bolts
wildHunter.boltCount = 2000

-- Invisible Citizen skills no Act gives: the Wild Hunter learns them at 3300
wildHunter.skill = {
	capture = 30001061,
	callOfTheHunter = 30001062,
}
wildHunter.skillLevel = 1

wildHunter.habitatEvent = "jaguar_habitat"
-- Twenty minutes in the habitat, then back to the Secret Plaza
wildHunter.habitatSeconds = 20 * 60

function wildHunter.isWildHunter(job: number): boolean
	return resistance.classOf(job) == wildHunter.row
end

-- Quest.wz Say 23012 start: Belle's true self and the Wild Hunter's ways
function wildHunter.offerPath(npc: Npc, quest: Quest): boolean
	return resistance.offer(npc, quest, {
		"(Belle stretches her arms luxuriously behind her.)\r\nAhhh, it is such a treat not to have to pretend I'm frightened of every little thing that walks or crawls like I do back in town. I know we've met, but let me introduce my true self. I am #p2151002#, Bowman instructor of the Resistance.",
		"You may think you know about Bowmen. You don't. The Bowmen of the Resistance don't stand at a distance, firing arrows like pansies. Ha! Far from it. OUR Bowmen are called #bWild Hunters#k, and we're fierce like none other.",
		"Wild Hunters are #bmounted Bowmen#k. We attack while mounted on the back of wild creatures. And we fear nothing.",
		"Our mounts allow us to travel fast and far, wind on our faces. It is what we live for! But don't underestimate our melee prowess, either. #bOur mounts are well-trained and can bite enemies who get too close#k. Wild Bowmen use mounts for both travel and combat.",
	}, "Some accuse us of basking in violence and say we're barbaric compared to our poised, sophisticated Bowmen counterparts.\r\n(Belle snarls.)\r\nLet them talk! Edelstein is in the danger. Ridding the town of the Black Wings is all that matters. WE have no time for idle gossip. So. Will you join us? Say the word and I will turn you into a Wild Hunter.", "Not interested? Well, perhaps you should think about becoming a Battle Mage then? Talk to #p2151001# for more information on Battle Mages.")
end

-- The end of 23012 (q23012e): 3300, AP to DEX, the crossbow, bolts, medal and the two Citizen skills
function wildHunter.finishPath(npc: Npc, user: User, quest: Quest)
	if user.job ~= resistance.job.citizen then
		npc:sayOk("You have already chosen your path.")
		return
	end
	if not npc:askYesNo("I love your enthusiasm! But have you really thought about this? Wild Hunters can be very powerful, but they can also be hard to control. Commanding your mount while simultaneously using your attack skills require excellent reflexes. Are you sure that you'll be able to handle it?") then
		npc:sayOk("Take your time. Come back when you have made up your mind.")
		return
	end
	local gifts = { [wildHunter.item.crossbow] = 1, [wildHunter.item.bolt] = wildHunter.boltCount }
	if not resistance.advance(npc, user, quest, wildHunter.row.firstJob, resistance.medal.beginner, gifts) then
		return
	end
	user:resetAp("dex")
	user:teachSkill(wildHunter.skill.capture, wildHunter.skillLevel)
	user:teachSkill(wildHunter.skill.callOfTheHunter, wildHunter.skillLevel)
	npc:sayNext("From now on, you are a #bWild Hunter#k of the Resistance. Take this crossbow and these bolts, and wear the medal with pride.")
	npc:sayNextPrev("A Wild Hunter is nothing without a mount. Talk to me again and I'll tell you how to tame your very own jaguar.")
end

-- The start of 23015 (q23015s): no end demand, so it starts and completes at once
function wildHunter.tameAJaguar(npc: Npc, quest: Quest)
	npc:sayNext("In order to use the Riding Skill, the most basic skill for Wild Hunters, you must first capture a jaguar. Wild Hunters can tame and mount jaguars. Now, you just need to find out where the jaguars are...")
	if not npc:askAccept(`Talk to #b#p{resistance.npc.blackJack}##k right here in the Secret Plaza. He'll take you to the #b#m{resistance.field.jaguarHabitat}##k, where you can use your #bCapture#k skill to tame a jaguar. Ready?`) then
		npc:sayOk("A Wild Hunter without a jaguar? Think it over.")
		return
	end
	resistance.startAndComplete(quest)
	npc:sayOk(`You can enter the #b#m{resistance.field.jaguarHabitat}##k any time by talking to #eBlack Jack#n. Hit a jaguar until it's weak, then use Capture to tame it.`)
end

-- The end of 23024 (q23024e): the Black Wings Report buys the 2nd job
function wildHunter.finishSecondJob(npc: Npc, user: User, quest: Quest)
	local report = wildHunter.row.report
	if not user:hasItem(report) then
		npc:sayOk(`Hm, you haven't completed the mission. When you go to the #b#m{resistance.field.airField}##k, you'll see a member of the Black Wings carrying a report from the outside world. Eliminate him and take the #breport#k.`)
		return
	end
	npc:sayNext("You got the report! And you even got some payback on Schiller, I bet. Ha! Fight with style, with a dash of grudge, just like I said.")
	if not npc:askYesNo("You've proven yourself in a real fight against the Black Wings. Ready to become stronger?") then
		npc:sayOk("Come back when you're ready.")
		return
	end
	if not resistance.advance(npc, user, quest, wildHunter.row.secondJob, resistance.medal.intermediate, { [report] = -1 }) then
		return
	end
	npc:sayOk("There. Your new skills will let you hunt faster and harder. Don't let it go to your head, though. The Black Wings are only getting started.")
end

-- The end of 23034 (q23034e): the Energy Conducting Device destroyed, the 3rd job
function wildHunter.finishThirdJob(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		npc:sayOk(`You haven't destroyed the #r#o{resistance.mob.energyConductingDevice}##k yet? As I expected, it isn't easy. First, look for ways to disguise yourself as a Black Wing.`)
		return
	end
	npc:sayNext(`You destroyed the #o{resistance.mob.energyConductingDevice}#! The town's energy problems should ease up now. I knew you could do it.`)
	if not npc:askYesNo("You've proven yourself capable of using stronger skills. Shall I teach them to you?") then
		npc:sayOk("Come back when you're ready.")
		return
	end
	if not resistance.advance(npc, user, quest, wildHunter.row.thirdJob, resistance.medal.graduate) then
		return
	end
	npc:sayOk("You're one of the best hunters in the Resistance now. Keep it up.")
end

-- The end of 23050 (q23050e) at the jailed Belle: the generator is gone, the Hideout Return Scroll takes both home
function wildHunter.finishNewWeapon(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		npc:sayOk(`The #r#o{resistance.mob.poisonGasGenerator}##k still stands! Quick, destroy it. I knew I should've brought more antidotes and potions.`)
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

-- The start of 23053 (q23053s): Belle's last lesson, the 4th job
function wildHunter.surpass(npc: Npc, user: User, quest: Quest)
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
	if not resistance.advance(npc, user, quest, wildHunter.row.fourthJob, resistance.medal.superior) then
		return
	end
	npc:sayNext("I've also given you some skills that I know of but haven't mastered yet. I have a hunch that you'll be able to master them. After all, you're like the Resistance's hero now.")
	npc:sayNextPrev("Could this be my last lesson with you? Nah, can't be. You may be stronger, but I'm still smarter. I'm sure there's plenty more you can learn from me. So I'll see you at your next lesson...whenever that is...")
end

-- Quest.wz Say 23021 end and 23024 start: the airship mission
local function secondJobMission(npc: Npc, user: User): boolean
	local row = wildHunter.row
	local call = user:quest(row.secondJobCall)
	if call.state == kStarted then
		if not npc:askAccept("(Belle is sharpening her weapons when you approach.)\r\nAh, you're here. It's been a while since we've met up here. You have no idea how FRUSTRATING it is to pretend to be a weak, fragile woman. Anyway, I have a mission for you. I chose it specifically because it was difficult. You're not going to run away, are you?") then
			npc:sayOk("Wild Hunters fear nothing. Come back when you remember that.")
			return true
		end
		if not call:complete() then
			return true
		end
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
		wildHunter.finishSecondJob(npc, user, mission)
		return true
	end
	return false
end

-- Quest.wz Say 23031 end and 23034 start: the Power Plant mission
local function thirdJobMission(npc: Npc, user: User): boolean
	local row = wildHunter.row
	local call = user:quest(row.thirdJobCall)
	if call.state == kStarted then
		npc:sayNext("I can tell you've gotten stronger. You would be a valuable member of the police force if you joined, you know... If only those Black Wings weren't in the way...")
		if not npc:askAccept("Anyway, you're not here to chat. I have a mission for you, and it is not an easy one. So, you ready?") then
			npc:sayOk("Take a breath. Then come back.")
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
		wildHunter.finishThirdJob(npc, user, mission)
		return true
	end
	return false
end

local function fourthJob(npc: Npc, user: User): boolean
	local row = wildHunter.row
	local surpass = user:quest(row.surpassQuest)
	if surpass.state == kNotStarted and surpass:canStart() then
		wildHunter.surpass(npc, user, surpass)
		return true
	end
	if resistance.isStarted(user, row.fourthJobCall) or resistance.isStarted(user, row.rescueQuest) then
		npc:sayOk(`#b(Belle's spot is empty. Something must have happened. #p{resistance.npc.claudine}# may know more.)#k`, player)
		return true
	end
	return false
end

-- The next call the Headmaster holds for this job, when the client has not started it yet
local function pointToFerdi(npc: Npc, user: User): boolean
	local row = wildHunter.row
	local due = (user.job == row.firstJob and user:questState(row.secondJobCall) == kNotStarted and user.level >= 30)
		or (user.job == row.secondJob and user:questState(row.thirdJobCall) == kNotStarted and user.level >= 60)
		or (user.job == row.thirdJob and user:questState(row.fourthJobCall) == kNotStarted and user.level >= 100)
	if due then
		npc:sayOk(`The Headmaster has been looking for you. Go see #b#p{resistance.npc.ferdi}##k in #m{resistance.field.edelstein}#.`)
	end
	return due
end

-- Belle (2151002, Npc.wz script bell) without the bulb: every quest of the Wild Hunter line she owns
function wildHunter.belle(npc: Npc, user: User)
	local row = wildHunter.row
	if user.job == resistance.job.citizen then
		local path = user:quest(row.pathQuest)
		if path.state == kStarted or path.state == resistance.kCompleted then
			wildHunter.finishPath(npc, user, path)
			return
		end
		if path.state == kNotStarted and path:canStart() then
			if wildHunter.offerPath(npc, path) then
				wildHunter.finishPath(npc, user, path)
			end
			return
		end
		if resistance.otherPathStarted(user, row.pathQuest) then
			npc:sayOk("You have already chosen another path. If you change your mind, forfeit it in your Quest Window and come see me.")
			return
		end
		npc:sayOk("Hmph. Come back once you're a member of the Resistance and at least #bLv. 10#k.")
		return
	end
	if not wildHunter.isWildHunter(user.job) then
		npc:sayOk("Hmm...you want to talk? All right, I love animals, you know...especially cats. They're just so elegant and graceful.")
		return
	end
	local taming = user:quest(wildHunter.quest.tamingAJaguar)
	if taming.state == kStarted or (taming.state == kNotStarted and taming:canStart()) then
		wildHunter.tameAJaguar(npc, taming)
		return
	end
	if secondJobMission(npc, user) or thirdJobMission(npc, user) or fourthJob(npc, user) or pointToFerdi(npc, user) then
		return
	end
	npc:sayOk(`Need a new jaguar? #b#p{resistance.npc.blackJack}##k can take you to the #b#m{resistance.field.jaguarHabitat}##k any time.`)
end

-- Belle in Gelimer's jail (2159111): 23044 ends here, 23050 starts and ends here
function wildHunter.jailedBelle(npc: Npc, user: User)
	local row = wildHunter.row
	local rescue = user:quest(row.rescueQuest)
	if rescue.state == kStarted then
		if not rescue:canComplete() then
			npc:sayOk(`(You hear a snarl.) Who's there?! You need the #b#t{row.returnScroll}##k to get us out of here. Did you lose it?`)
			return
		end
		npc:sayNext("(You hear a snarl.)\r\nWho's there?! Show yourself! Wait, is that #h #? #h #! You're here to rescue me? I suppose now isn't the time to express my shame in needing to be rescued...")
		if not rescue:complete() then
			return
		end
	end
	local weapon = user:quest(row.weaponQuest)
	local generator = `#o{resistance.mob.poisonGasGenerator}#`
	if weapon.state == kNotStarted and weapon:canStart() then
		if resistance.offer(npc, weapon, {
			`(Belle stares fiercely around the room.)\r\nGood, now I can finally talk. Where to begin... When I first started this mission, I was just going to stop them from building their new weapon, but when I got here, it was already done. It was a #r{generator}#k...`,
			"So I had to move on to plan B: rip the weapon to pieces. But I got a little carried away and couldn't endure the poison. In the end, it knocked me out and I woke up in a cage...",
		}, "With your scroll, it'd be easy to escape this place, but I want my vengeance on that weapon! Plus, a device of that magnitude could wipe out all of Edelstein in an instant. No, we cannot let it exist.", "If those miserable Black Wings use the poison gas to attack our town, the entire town will be wiped out! Think it over! You're as good as condemning your neighbors to death!") then
			npc:sayNext("(Belle snarls.)\r\nTo be honest, you probably won't be able to endure the poison, but that shouldn't stop you from trying. Didn't stop me... But I have faith in you. No other student has ever progressed as quickly as you. If anyone can do this, it is you.")
			npc:sayNextPrev(`The new weapon isn't far. You see that #bdoor#k? That old coot, #p{resistance.npc.gelimer}#, was goading me, placing my cage right next to the weapon. But we are short on time! Quickly! Destroy it before he can whet the appetite of his new weapon on Edelstein!`)
		end
		return
	end
	if weapon.state == kStarted then
		wildHunter.finishNewWeapon(npc, user, weapon)
		return
	end
	npc:sayOk("Cough, cough! Get me out of here before Gelimer comes back...")
end

-- Black Jack (2151008, Npc.wz script jaguar_in): only a Wild Hunter may enter the habitat
function wildHunter.blackJack(npc: Npc, user: User)
	if not wildHunter.isWildHunter(user.job) then
		npc:sayOk("Grrrr....(You can't enter. Only Wild Hunters may enter.)")
		return
	end
	if npc:askYesNo(`Do you want to enter the #b#m{resistance.field.jaguarHabitat}##k?`) then
		user:createInstance(wildHunter.habitatEvent, resistance.field.jaguarHabitat)
	end
end

return wildHunter
