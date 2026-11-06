--!strict
-- The Aran story up to the 1st job: Athena and the Lost Kid, the penguins, Lilin and the Giant Polearm
local aran = require("lib/aran")
local aranJob = require("lib/aran_advancement")

local story = {}

local player = { playerSpeaks = true }

-- LP 603 automated hints (UI.wz tutorial.img) the tutor shows after each penguin
story.hint = {
	drinkPotion = 14,
	skillWindow = 15,
	equipWeapon = 16,
	quickSlots = 17,
	breakBoxes = 18,
	sitOnChair = 19,
}

-- The experience each penguin gives with its gift
local penguinExp = {
	returnOfTheHero = 16,
	missingWeapon = 35,
	abilitiesLost = 57,
	giftForTheHero = 95,
}

-- The Quest.wz lvmin of 21014 and of 21100 / 21101
story.accountLevel = 5
story.firstJobLevel = 10

local rewardHeader = "\r\n\r\n#fUI/UIWindow2.img/QuestIcon/4/0#\r\n"
local expHeader = "\r\n#fUI/UIWindow2.img/QuestIcon/8/0# "

local function rewardText(items: { [number]: number }, exp: number): string
	local ids: { number } = {}
	for id in items do
		table.insert(ids, id)
	end
	table.sort(ids)
	local lines = rewardHeader
	for _, id in ids do
		lines ..= `#i{id}# {items[id]} #t{id}#\r\n`
	end
	return `{lines}{expHeader}{exp} exp`
end

-- The Giant Polearm's click hint after The Five Heroes (21100), once
function story.pointAtPolearm(user: User)
	if aran.firstTime(user, "clickPoleArm") then
		user:showReservedEffect(aran.scenePath("ClickPoleArm"))
	end
end

export type Step = {
	quest: number,
	start: ((npc: Npc, user: User, quest: Quest) -> ())?,
	finish: ((npc: Npc, user: User, quest: Quest) -> ())?,
	-- What the NPC says while the quest is started and its end demand is not met
	waiting: string?,
}

-- Runs the first step this NPC can start or end. False when none applies
function story.runSteps(npc: Npc, user: User, steps: { Step }): boolean
	for _, step in steps do
		local quest = user:quest(step.quest)
		local start = step.start
		if quest.state == aran.kNotStarted and start ~= nil and quest:canStart(npc.id) then
			start(npc, user, quest)
			return true
		end
		if quest.state == aran.kStarted then
			local finish = step.finish
			if finish ~= nil and quest:canComplete(npc.id) then
				finish(npc, user, quest)
				return true
			end
			if step.waiting ~= nil then
				npc:sayOk(step.waiting :: string)
				return true
			end
		end
	end
	return false
end

-- Find the Missing Kid 1 (21000) start, q21000s and Athena (1209000)
function story.offerMissingKid(npc: Npc, user: User, quest: Quest)
	if not npc:askAccept("Oh, no! I think there's still a child in the forest! Aran, I'm very sorry, but could you rescue the child? I know you're injured, but I don't have anyone else to ask!") then
		npc:sayOk("No, Aran... We can't leave a kid behind. I know it's a lot to ask, but please reconsider. Please!")
		return
	end
	if not quest:start() then
		return
	end
	user:showAvatarOriented(aran.guidePath("tutorialArrow1"))
	npc:sayNext("#bThe child is probably lost deep inside the forest!#k We have to escape before the Black Mage finds us. You must rush into the forest and bring the child back with you!")
	npc:sayNextPrev("Don't panic, Aran. If you wish to check the status of the quest, press #bQ#k and view the Quest window.")
	npc:sayOk("Please, Aran! I'm begging you. I can't bear to lose another person to the Black Mage!")
end

local athenaSteps: { Step } = {
	{
		quest = aran.quest.findTheMissingKid1,
		start = story.offerMissingKid,
		waiting = "Wait, where's the kid? We can't leave without him! Please go to the forest and find the child for me!",
	},
}

-- Athena Pierce (1209000, Npc.wz talkHelena): the escape, the scream, then the missing child
function story.athena(npc: Npc, user: User)
	local helena = user:quest(aran.quest.helenaRecord)
	if helena.record ~= aran.helenaTalked then
		npc:sayNext("Aran, you're awake! How are you feeling? Hm? You want to know what's been going on?")
		npc:sayNextPrev("We're almost done preparing for the escape. You don't have to worry. Everyone I could possibly find has boarded the ark, and Shinsoo has agreed to guide the way. We'll head to Victoria Island as soon as we finish the remaining preparations.")
		npc:sayNextPrev("The other heroes? They've left to fight the Black Mage. They're buying us time to escape. What? You want to fight with them? No! You can't! You're hurt. You must leave with us!")
		user:showReservedEffect(aran.scenePath("Trio"))
		helena:setRecord(aran.helenaTalked)
	end
	if story.runSteps(npc, user, athenaSteps) then
		return
	end
	npc:sayOk("We must leave before the Black Mage comes!")
end

-- Find the Missing Kid 2 (21001) start, q21001s: the act puts the child in the Etc inventory
function story.offerTakeKidBack(npc: Npc, user: User, quest: Quest)
	if not npc:askAccept("*Sniff sniff* I was so scared... Please take me to Athena Pierce.") then
		npc:sayOk("*Sob* Aran has declined my request!")
		return
	end
	if not user:canExchange({ [aran.item.lostChild] = 1 }) then
		npc:sayOk("#b(Your Etc inventory is full. Make some room before you pick up the child.)#k", player)
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk(`#b(Hold the child tight and carry him back the way you came, to #p{aran.npc.athenaArk}#.)#k`, player)
	-- CField::ApplyUserLook 0x78B2F0 runs only on field entry
	user:warp(aran.field.deadEndForest, aran.deadEndForestKidPortal)
end

-- The end of 21000 at the Lost Kid (a plain act), then 21001
local function findKid(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Wah! *Sniff sniff* Hey, that's Aran! Are you here to rescue me?")
	if not quest:complete() then
		return
	end
	local takeBack = user:quest(aran.quest.findTheMissingKid2)
	if takeBack.state == aran.kNotStarted and takeBack:canStart() then
		story.offerTakeKidBack(npc, user, takeBack)
	end
end

local lostKidSteps: { Step } = {
	{ quest = aran.quest.findTheMissingKid1, finish = findKid },
	{
		quest = aran.quest.findTheMissingKid2,
		start = story.offerTakeKidBack,
		waiting = "I was really scared... *Sniff sniff* Please take me back to Athena Pierce!",
	},
}

-- Lost Kid (1209006), Dead End Forest (914000300)
function story.lostKid(npc: Npc, user: User)
	if story.runSteps(npc, user, lostKidSteps) then
		return
	end
	npc:sayOk("*Sniff sniff.* I'm lost.")
end

-- Athena and the hero part on the ark, then the Black Mage scenes
function story.farewell(npc: Npc, user: User)
	npc:sayNext("Oh, what a relief. I'm so glad...")
	npc:sayNextPrev("Hurry and board the ship! We don't have much time!", player)
	npc:sayNextPrev("We don't have any time to waste. The Black Mage's forces are getting closer and closer! We're doomed if we don't leave right this moment!")
	npc:sayNextPrev("Leave, now!", player)
	npc:sayNextPrev("Aran, please! I know you want to stay and fight the Black Mage, but it's too late! Leave it to the others and come to Victoria Island with us!")
	npc:sayNextPrev("No, I can't!", player)
	npc:sayNextPrev("Athena Pierce, why don't you leave for Victoria Island first? I promise I'll come for you later. I'll be alright. I must fight the Black Mage with the other heroes!", player)
	user:warp(aran.field.scene0)
end

-- Find the Missing Kid 2 (21001) end, q21001e: the act does not take the child, so the script does
function story.returnChild(npc: Npc, user: User, quest: Quest)
	if not npc:askYesNo("You made it back safely! What about the child?! Did you bring the child with you?!") then
		npc:sayOk("What about the child? Please give me the child.")
		return
	end
	if not quest:complete() then
		return
	end
	user:removeItem(aran.item.lostChild)
	story.farewell(npc, user)
end

local athenaArkSteps: { Step } = {
	{
		quest = aran.quest.findTheMissingKid2,
		finish = story.returnChild,
		waiting = "What about the child? Please give me the child.",
	},
}

-- Athena Pierce (1209007), Ready to Leave (914000500). A hero who left the farewell early is sent on
function story.athenaArk(npc: Npc, user: User)
	if story.runSteps(npc, user, athenaArkSteps) then
		return
	end
	if user.job == aran.job.legend and aran.isCompleted(user, aran.quest.findTheMissingKid2) then
		story.farewell(npc, user)
		return
	end
	npc:sayOk("We must leave now! Hurry!")
end

-- The Return of the Hero (21010) start, q21010s: Puka's potion, which the end demand wants drunk
function story.offerReturnOfTheHero(npc: Npc, user: User, quest: Quest)
	local potion = { [aran.item.rienRedPotion] = 1 }
	npc:sayNext(`Hm, what's a human doing on this island? Wait, it's #p{aran.npc.lilin}#. What are you doing here, #p{aran.npc.lilin}#? And who's that beside you? Is it someone you know, #p{aran.npc.lilin}#? What? The hero, you say?`)
	npc:sayNextPrev("     #i4001170#")
	npc:sayNextPrev(`Ah, this must be the hero you and your clan have been waiting for. Am I right, #p{aran.npc.lilin}#? Ah, I knew you weren't just accompanying an average passerby...`)
	if not npc:askAccept("Oh, but it seems our hero has become very weak since the Black Mage's curse. It only makes sense, considering that the hero has been asleep for hundreds of years. #bHere, I'll give you a HP Recovery Potion.#k") then
		npc:sayOk("Oh, no need to decline my offer. It's no big deal. It's just a potion. Well, let me know if you change your mind.")
		return
	end
	if not user:canExchange(potion) then
		npc:sayOk("Your Use inventory is full. Make some room, and I'll give you the potion.")
		return
	end
	if not quest:start() then
		return
	end
	user:exchange(potion)
	user:tutorHint(story.hint.drinkPotion, aran.kTutorHintMs)
	npc:sayNext("Drink it first. Then we'll talk.")
	npc:sayOk("#b(How do I drink the potion? I don't remember...)#k", player)
end

-- The Return of the Hero (21010) end, q21010e: the potion is gone, so Puka gives more
function story.finishReturnOfTheHero(npc: Npc, user: User, quest: Quest)
	local reward = { [aran.item.rienRedPotion] = 5, [aran.item.rienBluePotion] = 5 }
	if not user:canExchange(reward) then
		npc:sayOk("I have a gift for you, but your Use inventory is full. Make some room first.")
		return
	end
	npc:sayNext(`We've been digging and digging inside the Ice Cave in the hope of finding a hero, but I never thought I'd actually see the day... The prophecy was true! You were right, #p{aran.npc.lilin}#! Now that one of the legendary heroes has returned, we have no reason to fear the Black Mage!`)
	npc:sayNextPrev("Oh, I've kept you too long. I'm sorry, I got a little carried away. I'm sure the other Penguins feel the same way. I know you're busy, but could you #bstop and talk to the other Penguins#k on your way to town? They would be so honored." .. rewardText(reward, penguinExp.returnOfTheHero))
	if not quest:complete() then
		return
	end
	user:exchange(reward)
	user:gainExp(penguinExp.returnOfTheHero)
	user:tutorHint(story.hint.skillWindow, aran.kTutorHintMs)
	npc:sayNext("Oh, you've leveled up! You may have even received some skill points. In Maple World, you can acquire 3 skill points every time you level up. Press the #bK key#k to view the Skill window.")
	npc:sayOk("#b(Everyone's been so nice to me, but I just can't remember anything. Am I really a hero? I should check my skills and see. But how do I check them?)#k", player)
end

local pukaSteps: { Step } = {
	{
		quest = aran.quest.returnOfTheHero,
		start = story.offerReturnOfTheHero,
		finish = story.finishReturnOfTheHero,
		waiting = "Don't feel like you need to save this potion for later use. Just drink it! It's not much, but it'll be enough to restore some of your HP.",
	},
}

-- Puka (1202001), Cold Forest 1 (140090100)
function story.puka(npc: Npc, user: User)
	if story.runSteps(npc, user, pukaSteps) then
		return
	end
	if aran.isCompleted(user, aran.quest.returnOfTheHero) then
		npc:sayOk("You are back, which means Lilin's wishes are coming true!")
		return
	end
	npc:sayOk("Rien is hardly ever visited by humans. Lilin is the only resident on the island.")
end

-- The Missing Weapon (21011) start at Puen, Quest.wz Say 21011
function story.offerMissingWeapon(npc: Npc, user: User, quest: Quest)
	npc:sayNext("I just heard someone say, 'The hero has returned!' Did I hear wrong, or is it...is it really true? So this...this person standing before me is the hero?!")
	npc:sayNextPrev("     #i4001172#")
	npc:sayNextPrev("Oh this is unreal... I can't believe I am staring right at a hero of Maple World! It's an honor! Here, let me shake your hand...and if you could give me a hug... Hehe, could you please sign this, too?")
	if not npc:askAccept("Ah, I'm so sorry. I was so happy to have finally met you that I guess I got a little carried away. Whew, deep breaths. Deep breaths. Okay, I feel better now. But um...can I ask you a favor? Please?") then
		npc:sayOk("Ah, okay. I understand. Heroes are very busy. *Sniff...* If you ever get any free time, though...")
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk(`My brother #b#p{aran.npc.puir}##k is just down the street, and he's been dying to meet you! I know you're busy, but could you please stop by and say hello to #p{aran.npc.puir}#? Please...`)
end

local puenSteps: { Step } = {
	{
		quest = aran.quest.missingWeapon,
		start = story.offerMissingWeapon,
		waiting = `You haven't talked to #b#p{aran.npc.puir}##k yet? He's riiight there. Are you nervous about approching a fan? I never knew heroes could be so shy...`,
	},
}

-- Puen (1202002), Cold Forest 2 (140090200)
function story.puen(npc: Npc, user: User)
	if story.runSteps(npc, user, puenSteps) then
		return
	end
	if aran.isCompleted(user, aran.quest.missingWeapon) then
		npc:sayOk("Thanks to you, this island will finally have signs of life!")
		return
	end
	npc:sayOk("It's a beautiful island for us, but it's a terrible place for humans to live.")
end

-- The Missing Weapon (21011) end, q21011e: Puir's sword
function story.finishMissingWeapon(npc: Npc, user: User, quest: Quest)
	local reward = { [aran.item.sword] = 1 }
	npc:sayNext(`Wait, are you... No way.... Are you the hero that #p{aran.npc.lilin}# has been talking about all this time?! #p{aran.npc.lilin}#! Don't just nod... Tell me! Is this the hero you've been waiting for?!`)
	npc:sayNextPrev("   #i4001171#")
	npc:sayNextPrev(`I'm sorry. I'm just so overcome with emotions... *Sniff sniff* My goodness, I'm starting to tear up. You must be so happy, #p{aran.npc.lilin}#.`)
	npc:sayNextPrev("Wait a minute... You're not carrying any weapons. From what I've heard, each of the heroes had a special weapon. Oh, you must have lost it during the battle against the Black Mage.")
	if not npc:askYesNo("This isn't good enough to replace your weapon, but #bcarry this sword with you for now#k. It's my gift to you. A hero can't be walking around empty-handed." .. rewardText(reward, penguinExp.missingWeapon)) then
		npc:sayOk("*sniff sniff* Isn't this sword good enough for you, just for now? I'd be so honored...")
		return
	end
	if not user:canExchange(reward) then
		npc:sayOk("Your Equip inventory is full. Make some room, and the sword is yours.")
		return
	end
	if not quest:complete() then
		return
	end
	user:exchange(reward)
	user:gainExp(penguinExp.missingWeapon)
	user:tutorHint(story.hint.equipWeapon, aran.kTutorHintMs)
	npc:sayOk("#b(Your skills are nowhere close to being hero-like... But a sword? Have you ever even held a sword in your lifetime? You can't remember... How do you even equip it?)#k", player)
end

local puirSteps: { Step } = {
	{ quest = aran.quest.missingWeapon, finish = story.finishMissingWeapon },
}

-- Puir (1202003), Cold Forest 2 (140090200)
function story.puir(npc: Npc, user: User)
	if story.runSteps(npc, user, puirSteps) then
		return
	end
	if aran.isCompleted(user, aran.quest.missingWeapon) then
		npc:sayOk("Hopefully the weapon will provide you with some power.")
		return
	end
	npc:sayOk("I've always wanted to meet you.")
end

-- Abilities Lost (21012) start, q21012s: 3 Tutorial Murus
function story.offerAbilitiesLost(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Welcome, hero! What's that? You want to know how I knew who you were? That's easy. I eavesdropped on some people talking loudly next to me. I'm sure the rumor has spread through the entire island already. Everyone knows that you've returned!")
	npc:sayNextPrev("Anyway, what's with the long face? Is something wrong? Hm? You're not sure whether you're really a hero or not? You lost your memory?! No way... It must be because you were trapped inside the ice for hundreds and hundreds of years.")
	if not npc:askAccept("Hm, how about trying out that sword? Wouldn't that bring back some memories? How about #bfighting some monsters#k?") then
		npc:sayOk("Hm... You don't think that would help? Think about it. It could help, you know...")
		return
	end
	if not quest:start() then
		return
	end
	user:tutorHint(story.hint.quickSlots, aran.kTutorHintMs)
	npc:sayNext("It just so happens that there are a lot of #r#o9300383#s#k near here. How about defeating just #r3#k of them? It could help you remember a thing or two.")
	npc:sayOk("Ah, you've also forgotten how to use your skills? #bPlace skills in the quick slots for easy access.#k You can also place consumable items in the slots, so use the slots to your advantage.")
end

-- Abilities Lost (21012) end, q21012e: Purun's potions, Quest.wz Say 21012
function story.finishAbilitiesLost(npc: Npc, user: User, quest: Quest)
	local reward = { [aran.item.rienRedPotion] = 10, [aran.item.rienBluePotion] = 10 }
	if not user:canExchange(reward) then
		npc:sayOk("I have potions for you, but your Use inventory is full. Make some room first.")
		return
	end
	npc:sayNext("Seeing your face tells me you didn't get a whole lot out of defeating that monster, but don't worry. I am sure things will work out. Here's a potion for you. Good luck!" .. rewardText(reward, penguinExp.abilitiesLost))
	if not quest:complete() then
		return
	end
	user:exchange(reward)
	user:gainExp(penguinExp.abilitiesLost)
	npc:sayOk("#b(Even if you're really the hero everyone says you are... What good are you without any skills?)#k", player)
end

local purunSteps: { Step } = {
	{
		quest = aran.quest.abilitiesLost,
		start = story.offerAbilitiesLost,
		finish = story.finishAbilitiesLost,
		waiting = "I see that you have yet to defeat all the #r#o9300383#s#k yet. Take on about #r3#k of them, and maybe that'll jog your memory.",
	},
}

-- Purun (1202004), Cold Forest 3 (140090300)
function story.purun(npc: Npc, user: User)
	if story.runSteps(npc, user, purunSteps) then
		return
	end
	if aran.isCompleted(user, aran.quest.abilitiesLost) then
		npc:sayOk("I sincerely hope you recover your memory.")
		return
	end
	npc:sayOk("My level of knowledge should help you on your journey.")
end

-- A Gift for the Hero (21013) start, q21013s: the parts are in the boxes (reactor rienItem0)
function story.offerGiftForTheHero(npc: Npc, user: User, quest: Quest)
	npc:askMenuText("Ah, you're the hero. I've been dying to meet you.\r\n#b#L0#(Seems a bit shy...)#l#k")
	if not npc:askAccept("I have something I've been wanting to give you as a gift for a very long time... I know you're busy, especially since you're on your way to town, but will you accept my gift?") then
		npc:sayOk("I'm sure it will come in handy during your journey. Please, don't decline my offer.")
		return
	end
	if not quest:start() then
		return
	end
	user:tutorHint(story.hint.breakBoxes, aran.kTutorHintMs)
	npc:sayOk(`The parts of the gift have been packed inside a box nearby. Sorry to trouble you, but could you break the box and bring me a #b#t{aran.item.pieceOfBamboo}##k and some #b#t{aran.item.wood}##k? I'll assemble them for you right away.`)
end

-- A Gift for the Hero (21013) end, q21013e: the parts become the Bamboo Chair
function story.finishGiftForTheHero(npc: Npc, user: User, quest: Quest)
	local gift = { [aran.item.bambooChair] = 1 }
	local trade = { [aran.item.pieceOfBamboo] = -1, [aran.item.wood] = -1, [aran.item.bambooChair] = 1 }
	if not user:canExchange(trade) then
		npc:sayOk("I'd love to give you the chair, but your Set-up inventory is full. Make some room first.")
		return
	end
	npc:sayNext("Ah, you've brought all the components. Give me a few seconds to assemble them... Like this... And like that... and..." .. rewardText(gift, penguinExp.giftForTheHero))
	if not quest:complete() then
		return
	end
	user:exchange(trade)
	user:gainExp(penguinExp.giftForTheHero)
	user:tutorHint(story.hint.sitOnChair, aran.kTutorHintMs)
	npc:sayNext("Here, a fully-assembled chair, just for you! I've always wanted to give you a chair as a gift, because I know a hero can occasionally use some good rest. Tee hee.")
	npc:sayOk("A hero is not invincible. A hero is human. I'm sure you will face challenges and even falter at times. But you are a hero because you have what it takes to overcome any obstacles you may encounter.")
end

local putzkiSteps: { Step } = {
	{
		quest = aran.quest.giftForTheHero,
		start = story.offerGiftForTheHero,
		finish = story.finishGiftForTheHero,
		waiting = `Haven't you found the #b#t{aran.item.pieceOfBamboo}##k and #b#t{aran.item.wood}##k yet? I stored those items in a box nearby, so all you'll need to do is break the box and bring back the items. You can break boxes by swinging at them like you're attacking a monster.`,
	},
}

-- Putzki (1202005), Cold Forest 4 (140090400)
function story.putzki(npc: Npc, user: User)
	if story.runSteps(npc, user, putzkiSteps) then
		return
	end
	if aran.isCompleted(user, aran.quest.giftForTheHero) then
		npc:sayOk("Please think of me whenever you take a seat on that chair.")
		return
	end
	npc:sayOk("I want to make something useful for you.")
end

-- Lilin's Account (21014) start at Lilin, Quest.wz Say 21014 (no startscript)
function story.offerAccount(npc: Npc, user: User, quest: Quest)
	npc:sayNext("You must be confused in more ways than one. It's totally understandable, seeing that you just recently awoke inside the ice cave with no recollection of your past. Add to that my calling you a hero, and...I totally understand. I'll explain to you in detail exactly what happened.")
	npc:sayNextPrev("A few hundred years ago, the whole world was under the reign of the evil Black Mage. Using his tremendous power, the Black Mage led Maple World closer and closer to destruction, and he almost succeeded.")
	npc:sayNextPrev("Many people valiantly tried to keep the Black Mage from ruining their lives, but they were not strong enough. It reached the point where the whole world was on the verge of utter destruction, and that's when a few brave souls made a pivotal decision. They would battle the Black Mage head-on, all by themselves, to buy the rest of us time to find refuge in places far, far away.")
	npc:sayNextPrev("No one knows the details of the battle, only the results: The Black Mage was sealed away while the heroes made the ultimate sacrifice and disappeared. Thanks to them, Maple World finally found peace and...that was that. Sadly, it didn't take long for people to forget the heroes.")
	npc:sayNextPrev("A lot of time passed, then a Book of Prophecy appeared out of nowhere. According to that book, the Black Mage had cast one final curse on the heroes before he lost his powers. That final curse wiped the heroes of all their memories and abilities, and trapped them in ice for hundreds of years.")
	npc:sayNextPrev("Everyone thought the book was a bunch of garbage, but one race thought otherwise and began conducting research on the Book of Prophecy. I am the last remaining member of the race, and that's why I've been waiting on this island, knowing that one day, the heroes would reawaken.")
	if not npc:askAccept("And here you are! One of the very heroes that the Book of Prophecy mentions. One of the heroes that saved Maple World, only to be tragically forgotten by Maplers over the years. And I am certain that you're the hero that will save us once more. Do you get it now?") then
		npc:sayOk("You must be a bit overwhelmed with everything that I threw at you just now. If you didn't catch it all, I'm more than happy to tell you the story once more. Tell me when you're ready.")
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk("Are you sure? Because you look a bit dazed. Hmmm, just to make sure you really processed everything I just said, I'm going to give you a pop quiz about it. Tell me when you're ready to start.")
end

type QuizQuestion = {
	question: string,
	-- The 0-based choice; Quest.wz stop/<n>/answer holds it 1-based
	answer: number,
	wrong: { [number]: string },
}

-- Quest.wz Say 21014 end: the pop quiz
local accountQuiz: { QuizQuestion } = {
	{
		question = "Okay, first question. What was the name of the wizard that held Maple World in his evil hands?\r\n#b#L0#White Mage#l\r\n#L1#Black Mage#l\r\n#L2#Pale Mage#l\r\n#L3#Brown Mage#l#k",
		answer = 1,
		wrong = {
			[0] = "White Mage... I hear that there's someone that heavily resembles that description on Victoria Island, but...that's not who we're talking about here.",
			[2] = "...a Pale Mage? That's strange. Is that even a name of a wizard?",
			[3] = "Brown Mage...sounds a bit fishy, don't you think? No, that is incorrect.",
		},
	},
	{
		question = "Second question. The heroes, including you, decided to battle the Black Mage to buy everyone else time to find refuge somewhere far away. The result of this final battle was mentioned in the Book of Prophecy. What was the result?\r\n#b#L0#Defeated the Black Mage#l\r\n#L1#Made peace with the Black Mage#l\r\n#L2#Sealed away the Black Mage#l\r\n#L3#Became lovers with the Black Mage#l#k",
		answer = 2,
		wrong = {
			[0] = "If the Black Mage had been soundly defeated back then, then we wouldn't have to worry anymore. Unfortunately, that's incorrect.",
			[1] = "Made peace with the Black Mage...? Is that even possible? He's evil!",
			[3] = "What? In a relationship with the Black Mage...? Um, that wasn't even funny.",
		},
	},
	{
		question = "Here's the last question. Maple World may look peaceful on the surface, but it's really on the verge of chaos. That's because there's a rumor circulating about the Black Mage's impending resurrection. If that rumor turns out to be true, the Black Mage will make sure that he is successful this time, and the Maple World will not stand a chance. What should you do when this happens?\r\n#b#L0#Defeat the Black Mage and save the world#l#k",
		answer = 0,
		wrong = {},
	},
}

-- Lilin's Account (21014) end: the quiz, then the act's EXP
function story.finishAccount(npc: Npc, user: User, quest: Quest)
	for _, entry in accountQuiz do
		local choice = npc:askMenuText(entry.question)
		if choice ~= entry.answer then
			npc:sayOk(entry.wrong[choice] or "That's not it. Think about what I told you, and talk to me again.")
			return
		end
	end
	npc:sayNext("I see that you've been paying attention to everything that I've been telling you! You may have lost your memory and abilities, but...you're still a hero to all of us.")
	if not quest:complete() then
		return
	end
	npc:sayNext("The Book of Prophecy also states that the heroes will one day revive and defeat the Black Mage once and for all. You will fight the Black Mage again some day, with the fate of the whole world on your shoulder...")
	npc:sayOk("I'm sorry to catch you off-guard with all this talk. Let's make this simple. Your job now is to train hard to ensure that you can defeat the Black Mage when he makes his inevitable return. What do you say? Pretty simple, eh?")
end

-- Basic Fitness Training 1 (21015) start, q21015s
function story.offerBasicTraining1(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Alright, I've done enough explaining for now. Let's move on to the next stage. What's the next stage, you ask? I just told you. Train as hard as you can until you become strong enough to defeat the Black Mage with a single blow.")
	npc:sayNextPrev("You may have been a hero in the past, but that was hundreds of years ago. Even if it weren't for the curse of the Black Mage, all those years you spent frozen in time have stiffened your body. You must loosen up a bit and slowly regain your agility. How do you do that, you ask?")
	if not npc:askAccept("Don't you know that you must first master the fundamentals? So the wise thing to do is to begin with #bBasic Training#k. Oh, of course, I forgot that you lost your memory. Well, that's why I'm here. You'll just have to experience it yourself. Shall we begin?") then
		npc:sayOk("What are you so hesitant about? You're a hero! You gotta strike while the iron is hot! Come on, let's do this!")
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk("The population of Rien may be mostly Penguins, but even this island has monsters. You'll find #o0100131#s if you go to #b#m140020000##k, located on the right side of the town. Please defeat #r10 of those #o0100131#s#k. I'm sure you'll have no trouble defeating the #o0100131#s that even the slowest penguins here can defeat.")
end

-- Basic Fitness Training 2 (21016) start, q21016s
function story.offerBasicTraining2(npc: Npc, user: User, quest: Quest)
	if not npc:askAccept("Shall we continue with your Basic Training? Before accepting, please make sure you have properly equipped your sword and your skills and potions are readily accessible in Hotkeys.") then
		npc:sayOk("Are you not ready to hunt the #o0100132#s yet? Always proceed if and only if you are fully ready. There's nothing worse than engaging in battles without sufficient preparation.")
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk("Alright. This time, let's have you defeat #r#o0100132#s#k, which are slightly more powerful than #o0100131#s. Head over to #b#m140020100##k and defeat #r15#k of them. That should help you build your strength. Alright! Let's do this!")
end

-- Basic Fitness Training 3 (21017) start, q21017s
function story.offerBasicTraining3(npc: Npc, user: User, quest: Quest)
	npc:sayNext("It seems like you're warmed up now. This is when rigorous training can really help you build a strong foundation. Let's proceed with the Basic Training, shall we?")
	npc:sayNextPrev("Go defeat some #r#o0100133#s#k in #b#m140020200##k this time. I think about #r20#k should do it. Go on ahead and... Hm? Do you have something you'd like to say?")
	npc:sayNextPrev("Isn't the number getting bigger and bigger?", player)
	npc:sayNextPrev("Of course it is. What, are you not happy with 20? Would you like to defeat 100 of them instead? Oh, how about 999 of them? Someone in Sleepywood would be able to do it easily. After all, we are training...")
	npc:sayNextPrev("Oh no, no, no. Twenty is plenty.", player)
	if not npc:askAccept("You don't have to be so modest. I understand your desire to quickly become the hero you once were. This sort of attitude is what makes you a hero.") then
		npc:sayOk("#b(You declined out of fear, but it's not like you can run away like this. Take a big breath, calm down, and try again.)#k", player)
		return
	end
	if not quest:start() then
		return
	end
	npc:sayNext("#b(If you keep listening, you might end up having to take down 999 of them.)#k", player)
	npc:sayOk("Please go ahead and slay 20 #o0100133#s.")
end

-- Basic Fitness Test (21018) start, q21018s
function story.offerBasicTest(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Now, you will undergo a test that will determine whether you're fit or not. All you have to do is take on the most powerful monster on this island, #o0100134#s. About #r50#k of them would suffice, but...")
	if not npc:askAccept("We can't have you wipe out the entire population of #o0100134#s, since they aren't many of them out there. How about 5 of them? You're here to train, not to destroy the ecosystem.") then
		npc:sayOk("Oh, is 5 not enough? If you feel the need to train further, please feel free to slay more than that. If you slay all of them, I'll just have to look the other way even if it breaks my heart, since they will have been sacrificed for a good cause...")
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk("#o0100134#s can be found in deeper parts of the island. Continue going left until you reach #b#m140010200##k, and defeat #r5 #o0100134#s#k.")
end

local function roomForReward(npc: Npc)
	npc:sayOk("You've done well, but your inventory is too full for my reward. Make some room, then talk to me again.")
end

-- Basic Fitness Training 1 (21015) end at Lilin, Quest.wz Say 21015
local function finishBasicTraining1(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Were you able to defeat the #o0100131#s? I mean, those monsters are the easiest ones you can find around here. So easy that you can swing a sword around blindfolded and still defeat them. C'mon, a hero that's even slower than a penguin? That's embarassing...")
	if not quest:complete() then
		roomForReward(npc)
		return
	end
	npc:sayOk("That was a bit better than the penguins, but still not enough. Let's move to the next level. Talk to me when you're ready.")
end

-- Basic Fitness Training 2 (21016) end at Lilin, Quest.wz Say 21016
local function finishBasicTraining2(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Oh, you were able to defeat all the #o0100132#s like I asked? You do look like you have gotten a bit stronger. Somewhere on the scale of...penguins flapping their wings?")
	if not quest:complete() then
		roomForReward(npc)
		return
	end
	npc:sayOk("Train a bit more, and you may one day be strong enough to carry a penguin all by yourself. Now talk to me when you're ready to move on to the next level.")
end

-- Basic Fitness Training 3 (21017) end at Lilin, Quest.wz Say 21017 with its one-choice ask
local function finishBasicTraining3(npc: Npc, user: User, quest: Quest)
	npc:askMenuText("You were able to successfully defeat all the #o0100133#s. Were they enough for you to get some training done? I guess you'll need to take on about...300...of them now?\r\n#b#L0#(Oh heck no...)#l#k")
	npc:sayNext("Well, that was wishful thinking. You look like your stamina has significantly improved already. I don't think you'll need to go through 300 of them now.")
	if not quest:complete() then
		roomForReward(npc)
		return
	end
	npc:sayOk("Now I want you to go through a physical fitness test to see if you're ready for more. Talk to me when you're ready.")
end

-- The Five Heroes (21100) start, q21100s: Lilin is its end NPC too, so it starts and completes here
function story.offerFiveHeroes(npc: Npc, user: User, quest: Quest)
	npc:sayNext("There isn't much record left of the heroes that fought against the Black Mage. Even in the Book of Prophecy, the only information available is that there were five of them. There is nothing about who they were or what they looked like. Is there anything you remember? Anything at all?")
	npc:sayNextPrev("I don't remember a thing...", player)
	npc:sayNextPrev("As I expected. Of course, the curse of the Black Mage was strong enough to wipe out all of your memory. But even if that's the case, there has got to be a point where the past will uncover, especially now that we are certain you are one of the heroes. I know you've lost your armor and weapon during the battle but... Oh, yes, yes. I almost forgot! Your #bweapon#k!")
	npc:sayNextPrev("My weapon?", player)
	npc:sayNextPrev(`I found an incredible weapon while digging through blocks of ice a while back. I figured the weapon belonged to a hero, so I brought it to town and placed it somewhere in the center of the town. Haven't you seen it? #bThe #p{aran.npc.giantPolearm}##k...\r\n#i4032372#\r\n\r\nIt looks like this...`)
	npc:sayNextPrev(`Come to think of it, I did see a #p{aran.npc.giantPolearm}# in town.`, player)
	if not npc:askAccept(`Yes, that's it. According to what's been recorded, the weapon of a hero will recognize its rightful owner, and if you're the hero that used the #p{aran.npc.giantPolearm}#, the #p{aran.npc.giantPolearm}# will react when you grab the #p{aran.npc.giantPolearm}#. Please go find the #b#p{aran.npc.giantPolearm}# and click on it.#k`) then
		npc:sayOk(`What's stopping you? I promise, I won't be disappointed even if the #p{aran.npc.giantPolearm}# shows no reaction to you. Please, rush over there and grab the #p{aran.npc.giantPolearm}#. Just #bclick#k on it.`)
		return
	end
	if quest.state == aran.kNotStarted and not quest:start() then
		return
	end
	if not quest:complete() then
		return
	end
	story.pointAtPolearm(user)
	npc:sayOk(`If the #p{aran.npc.giantPolearm}# reacts to you, then we'll know that you're #bAran#k, the hero that wielded a #p{aran.npc.giantPolearm}#.`)
end

-- Basic Fitness Test (21018) end at Lilin, Quest.wz Say 21018, then 21100 at level 10
local function finishBasicTest(npc: Npc, user: User, quest: Quest)
	npc:sayNext("I see that you have defeated all 5 #o0100134#s. Have you noticed how much stronger you've gotten since the first training session? Well, now that you're ready, let's get on with the real training, and... Wait!")
	if not quest:complete() then
		roomForReward(npc)
		return
	end
	npc:sayNext("Come to think of it, I still have yet to ask you your name, dear hero. You are one of the five heroes, yes, but which of them are you? You lost all of your memories, so you probably can't answer...")
	npc:sayNextPrev("It's time for you to begin your real training so you can defeat the Black Mage, but we must first know which of the five heroes you are so we can create a training program that caters to your strengths. There's no point learning skills for weapons you've never used. That won't help you against the Black Mage either.")
	local fiveHeroes = user:quest(aran.quest.fiveHeroes)
	if fiveHeroes.state == aran.kNotStarted and fiveHeroes:canStart() then
		npc:sayNextPrev("But really...who are you?")
		story.offerFiveHeroes(npc, user, fiveHeroes)
		return
	end
	npc:sayOk(`But really...who are you? Keep training, and talk to me again when you reach #bLevel {story.firstJobLevel}#k.`)
end

-- The Mirror of Desire (21201) start at Lilin, Quest.wz Say 21201 (no startscript)
function story.offerMirrorOfDesire(npc: Npc, user: User, quest: Quest)
	npc:sayNext(`Seriously what happened to your polearm? What? The #p{aran.npc.giantPolearm}# talked to you in a human voice? Hmmm...that's really something. It is recorded that the heroes' weapons have identities of their own and talk like human beings, but I didn't think much of it. I guess it's true though.`)
	npc:sayNextPrev(`If it really is the voice of the polearm, then you'll need to pay attention. Just like #p{aran.npc.giantPolearm}# said, you must find a way to get back your memory concerning #p{aran.npc.giantPolearm}#. But how can... Wait a minute! I actually know of an item that may be perfect for this!`)
	npc:sayNextPrev(`Head west, past town, and you'll reach a dead end made of ice cliffs. Inside an ice cave around there, you'll find a mirror made of ice known as the #b#m{aran.field.mirrorCave}##k.`)
	npc:sayNextPrev("This mysterious mirror that was made by one of the workers from a long time ago is called the #bMirror of Desire#k, because it shows what you desire deep inside your heart, but it doesn't show EVERYTHING, so it's a bit hard to use.")
	npc:sayNextPrev("The mirror only shows things that are directly related to you, and it only shows the concrete person or thing of your desire, nothing abstract. You need to really focus on a specific target and desire to see that target in the mirror, and it will appear.")
	if not npc:askAccept("Your memories are too broad and abstract, which is too much for the Mirror of Desire to handle. But now we have a specific target, your polearm, so you may actually get to see something. Go ahead and try it.") then
		npc:sayOk("Eh? Do you not like things that are unscientific? Come on, you've just reemerged from a block of ice that you were trapped in for hundreds of years and you're talking about science?")
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk("Don't forget, it must be a specific target that's related to you. Then you might see something in the Mirror of Desire.")
end

-- Making Red Jade (21302) start at Lilin, Quest.wz Say 21302 (no startscript)
function story.offerMakingRedJade(npc: Npc, user: User, quest: Quest)
	npc:sayNext("What happened this time? Hmmm, so you need the polearm's gem? My goodness, that weapon definitely has an attitude, but you can't ignore its pleas either....")
	npc:sayNextPrev(`#t{aran.item.redJade}# is probably a gem that has the power to exponentially expand the weapon's powers, which means you'll have to cater to its wishes and get a #t{aran.item.redJade}# as it wishes.`)
	if not npc:askAccept("What? You don't know how? That's easy! This is directly related to you, you have a specific target, and you even have a specific wish. That means you can use the #bMirror of Desire#k! Go ahead!") then
		npc:sayOk("...Eh? What is it? Are there side effects to using the Mirror of Desire? Or do you really not like anything that seems to have to do with the occult? I refuse to put up with whiners!")
		return
	end
	if not quest:start() then
		return
	end
	npc:sayOk(`You did not forget where the Mirror of Desire is, did you? You'll find it inside the #m{aran.field.mirrorCave}# on Ice Cliff. Ice Cliff is left out of town, as far as you can go. The #b#t{aran.item.redJade}##k is there.`)
end

local function offerCallBack(npc: Npc, user: User, quest: Quest)
	aranJob.offerCallBack(npc, quest)
end

-- Lilin's quests in play order: the tutorial, 21100, and the starts of every advancement she owns
local lilinSteps: { Step } = {
	{ quest = aran.quest.lilinsAccount, start = story.offerAccount, finish = story.finishAccount },
	{
		quest = aran.quest.basicFitness1,
		start = story.offerBasicTraining1,
		finish = finishBasicTraining1,
		waiting = "What? You still haven't defeated #r10 #o0100131#s#k? You know even the penguins are faster than that, right? Now please head to #b#m140020000##k immediately.",
	},
	{
		quest = aran.quest.basicFitness2,
		start = story.offerBasicTraining2,
		finish = finishBasicTraining2,
		waiting = "I don't think you have defeated all the #r#o0100132#s#k yet. Please let me know when you have defeated all #r15#k of them. It's not that hard, is it? Come on, head to #b#m140020100##k.",
	},
	{
		quest = aran.quest.basicFitness3,
		start = story.offerBasicTraining3,
		finish = finishBasicTraining3,
		waiting = "It looks like you have yet to defeat #r20 #o0100133#s#k. Is that number so insignificant that you don't even want to start? Wow, seriously, heroes are different than regular folks. Now please head over to #b#m140020200##k.",
	},
	{
		quest = aran.quest.basicFitnessTest,
		start = story.offerBasicTest,
		finish = finishBasicTest,
		waiting = "Doesn't look like you have defeated #r5 #o0100134#s#k yet. You'll need to defeat all 5 of them to complete the Basic Training. Please head to #b#m140010200##k and complete your training.",
	},
	{ quest = aran.quest.fiveHeroes, start = story.offerFiveHeroes },
	{
		quest = aran.quest.rightfulOwner,
		start = offerCallBack,
		waiting = `Your #b#p{aran.npc.giantPolearm}##k in #b#m{aran.field.rien}##k is acting strange all of a sudden. According to the records, the Polearm acts this way when it is calling for its master. #bPerhaps it's calling for you.#k Please go and check things out.`,
	},
	{
		quest = aran.quest.mirrorOfDesire,
		start = story.offerMirrorOfDesire,
		waiting = "Head west of town and you'll find an ice cave. Go in the cave, and you'll see a mirror made purely of ice. Take the portal in front of the mirror, and you'll see what you truly desire through the Mirror of Desire.",
	},
	{
		quest = aran.quest.weaponNeverLeaves,
		start = offerCallBack,
		waiting = "Have you still not gone to see the polearm? It lights up like a disco ball, and I can't sleep because of it. Please go see the weapon and calm it down.",
	},
	{
		quest = aran.quest.makingRedJade,
		start = story.offerMakingRedJade,
		waiting = `Still not able to find what the polearm wanted? I'm telling you, the Mirror of Desire will tell you exactly where it is! Don't tell me you forgot how to get to #m{aran.field.mirrorCave}#. Just head all the way west past town.`,
	},
	{
		quest = aran.quest.weaponStartsAFight,
		start = offerCallBack,
		waiting = `Please, go and take care of #b#p{aran.npc.maha}##k! I have a feeling that if you don't go soon, it may be too late!`,
	},
}

-- A Legend between Lilin's steps: the level each next step waits for, or the Giant Polearm
local function lilinLegend(npc: Npc, user: User): boolean
	if aran.isCompleted(user, aran.quest.fiveHeroes) then
		story.pointAtPolearm(user)
		npc:sayOk(`If the #p{aran.npc.giantPolearm}# reacts to you, then we'll know that you're #bAran#k. Please go find the #b#p{aran.npc.giantPolearm}##k in the center of town and click on it.`)
		return true
	end
	if aran.isCompleted(user, aran.quest.basicFitnessTest) then
		npc:sayOk(`You've grown much stronger, but not quite enough yet. Keep training, and talk to me again when you reach #bLevel {story.firstJobLevel}#k.`)
		return true
	end
	if user:questState(aran.quest.lilinsAccount) == aran.kNotStarted and user.level < story.accountLevel then
		npc:sayOk(`You still look weak from your long sleep. Train a little, and talk to me again when you reach #bLevel {story.accountLevel}#k.`)
		return true
	end
	return false
end

-- Lilin (1201000, Npc.wz lilin), Rien: the instructor of the whole line, with no quest bulb needed
function story.lilin(npc: Npc, user: User)
	if story.runSteps(npc, user, lilinSteps) then
		return
	end
	if user.job == aran.job.legend and lilinLegend(npc, user) then
		return
	end
	npc:sayOk("Now that the hero's back, there's nothing to worry about.")
end

-- The Polearm-Wielding Hero (21101), q21101s: the polearm reacts, and the Legend becomes Aran
function story.grabPolearm(npc: Npc, user: User, quest: Quest)
	local medal = { [aran.medal.awakened] = 1 }
	if user.job ~= aran.job.legend then
		npc:sayOk("(It's a giant polearm. Hard to imagine someone can actually hold it up.)")
		return
	end
	npc:sayNext(`#b(You touch the #p{aran.npc.giantPolearm}#. The polearm is supposed to be ice cold, but it feels so...warm. Makes you feel like your old memories are starting to return.)#k`)
	npc:sayNextPrev("#b(...the hero that wielded the polearm was also the master of melee combat, with amazing strength and stamina...)#k")
	npc:sayNextPrev("#b(...the hero had high levels of STR but also some DEX, which meant the hero moved with agility...)#k")
	npc:sayNextPrev(`#b(Is this from your memories or the memories of a fellow hero...? In order to find out for sure, you have to touch the #p{aran.npc.giantPolearm}# one more time.)#k`)
	if not npc:askYesNo(`#b(Are you certain that you were the hero that wielded the #p{aran.npc.giantPolearm}#? Yes, you're sure. You better grab the #p{aran.npc.giantPolearm}# really tightly. Surely it will react to you.)#k`) then
		npc:sayOk("#b(You need to think about this for a second...)#k")
		return
	end
	if not user:canExchange(medal) then
		npc:sayOk("#b(Your Equip inventory is full. Make some room first.)#k")
		return
	end
	if quest.state == aran.kNotStarted and not quest:start() then
		return
	end
	if not quest:complete() then
		return
	end
	if not user:setJob(aran.job.aran1) then
		log(`[Aran] {user.name} completed {quest.id} but could not become job {aran.job.aran1}`)
		return
	end
	user:exchange(medal)
	npc:sayNext("#b(You might be starting to remember something...)#k", player)
	user:warp(aran.field.handedPoleArmScene)
end

local polearmSteps: { Step } = {
	{ quest = aran.quest.polearmWieldingHero, start = story.grabPolearm, finish = story.grabPolearm },
}

-- Giant Polearm (1201001), Rien: 21101 without the bulb
function story.giantPolearm(npc: Npc, user: User)
	if user.job == aran.job.legend and story.runSteps(npc, user, polearmSteps) then
		return
	end
	npc:sayOk("(It's a giant polearm. Hard to imagine someone can actually hold it up.)")
end

return story
