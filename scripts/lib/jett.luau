--!strict
-- The Jett line after the tutorial: Kyrin, Thunderhammer's 2nd and 3rd job, the Magatia and Leafre 4th job, the spaceship
local advancement = require("lib/job_advancement")
local direction = require("lib/direction")

local jett = {}

jett.kNotStarted = 0
jett.kStarted = 1
jett.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
jett.kSharedInstance = 0
-- The value the line's Quest.wz infoex demands read from a quest record
jett.recordDone = "1"
-- QuestEx key of Power Up (53253), set once the core is picked up on the Steep Hill
jett.coreFoundKey = "core"

jett.job = {
	jett1 = 508,
	jett2 = 570,
	jett3 = 571,
	jett4 = 572,
}

-- The Quest.wz lvmin of 53256, 53236, 53239, 53242 and 53249
jett.introLevel = 10
jett.secondJobLevel = 30
jett.thirdJobLevel = 60
jett.secretTradeLevel = 80
jett.fourthJobLevel = 100

jett.quest = {
	kyrinOfNautilus = 53256,
	henesys = 2683,
	greatBlacksmith = 53236,
	enhancingCore = 53237,
	enhancingBrokenCore = 53238,
	crackedCore = 53239,
	secretTrade = 53242,
	assembly = 53243,
	rendezvous = 53244,
	rendezvousRecord = 53248,
	suspiciousLetter = 53249,
	letterRecord = 53250,
	trackingSender = 53251,
	bunnyBattlers = 53252,
	powerUp = 53253,
	assemblyRecord = 53270,
	returnToSpaceship = 5755,
}

jett.field = {
	nautilusHarbor = 120000000,
	bowmanSchool = 100000201,
	masterForge = 552000071,
	blueOreCave = 552000072,
	blastFurnace = 552000073,
	rendezvousCave = 552000070,
	barrierCave = 552000074,
	magatia = 261000000,
	alcadnoSociety = 261010000,
	desertOfDreams = 260020620,
	leafre = 240000000,
	steepHill = 240010300,
	spaceshipCockpit = 620000000,
}

jett.npc = {
	kyrin = 1090000,
	athena = 1012100,
	thunderhammer = 9270091,
	han = 2111007,
	bedin = 2111008,
	bart = 1094000,
	eurek = 2040050,
	baroq = 9270090,
	burke = 9270084,
	kelm = 9201270,
	abbes = 9201271,
	gal = 9201272,
}

jett.item = {
	blueOre = 4033251,
	fireOre = 4033252,
	matterDisassembler = 4033250,
	burkesMessage = 2430752,
	bubblingDoll = 4000357,
	cheapPart = 4000358,
	brokenPart = 4000364,
}

jett.mob = {
	swashbuckler = 9420568,
	furnaceFerret = 9420569,
	henchman = 9420570,
}

-- The Quest.wz 53237 / 53239 end demand and the 53242 / 53243 item demand
jett.oreCount = 30
jett.materialCount = 50

-- The solo events of the two Black Barrier Caves
jett.event = {
	rendezvous = "jett_rendezvous",
	barrier = "jett_barrier",
}

-- The fragment each advancement replaces, Character.wz 1352300-1352303
jett.previousFragment = {
	[1352301] = 1352300,
	[1352302] = 1352301,
	[1352303] = 1352302,
} :: { [number]: number }

-- The Gaussfield Mark 2-4 of each advancement, by their Character.wz reqLevel 30, 50 and 70
jett.gun = {
	[570] = 1492140,
	[571] = 1492141,
	[572] = 1492142,
} :: { [number]: number }

local previousJob = {
	[570] = 508,
	[571] = 570,
	[572] = 571,
} :: { [number]: number }

function jett.isJett(user: User): boolean
	local job = user.job
	return job == jett.job.jett1 or job == jett.job.jett2 or job == jett.job.jett3 or job == jett.job.jett4
end

function jett.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == jett.kStarted
end

function jett.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == jett.kCompleted
end

-- A field script's private copy: moves the user into its own instance first
function jett.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == jett.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- Completes the quest (starting it first when needed), swaps the fragment, gives the gun, then the job
function jett.advance(npc: Npc, user: User, quest: Quest, job: number, fragment: number, cost: { [number]: number }?): boolean
	local previous = jett.previousFragment[fragment]
	local gun = jett.gun[job]
	if previous == nil or gun == nil or user.job ~= previousJob[job] or quest.state == jett.kCompleted then
		return false
	end
	local wearing = user:isWearing(previous)
	local items: { [number]: number } = if cost ~= nil then table.clone(cost) else {}
	if not wearing then
		if user:hasItem(previous) then
			items[previous] = -1
		end
		items[fragment] = 1
	end
	items[gun] = 1
	if not user:canExchange(items) then
		npc:sayOk("Make room in your Equip inventory first. I have something for you.")
		return false
	end
	if quest.state == jett.kNotStarted and not quest:start() then
		npc:sayOk("You are not ready for this yet.")
		return false
	end
	if not quest:complete() then
		npc:sayOk("You have not done everything I asked yet.")
		return false
	end
	user:exchange(items)
	if wearing and not user:wearNewEquip(fragment) then
		user:exchange({ [fragment] = 1 })
	end
	if not user:setJob(job) then
		log(`[Jett] character {user.id} could not become job {job}`)
	end
	return true
end

local function sendToForge(npc: Npc, user: User)
	if npc:askYesNo("Want me to show you the shortcut to the #bBlacksmith Laboratory#k again?") then
		user:warp(jett.field.masterForge)
	end
end

-- The Great Blacksmith (53236) at Kyrin: accepting takes the shortcut to the Master Forge
function jett.offerGreatBlacksmith(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kNotStarted or not quest:canStart() then
		npc:sayOk("Come back when you've grown a little stronger, yeah?")
		return
	end
	npc:sayNext("Level 30 already? Then it's time we did something about that broken #bCore Fragment#k of yours.")
	npc:sayNextPrev(`I know a blacksmith, #b#p{jett.npc.thunderhammer}##k. Arrogant as they come, but there's nothing he can't fix. If anyone can repair your core, it's him.`)
	if not npc:askAccept("You're lucky the #bblacksmith#k made time for you, y'know. He's always so busy. You shouldn't keep him waiting, so I'll show you the shortcut to the #bBlacksmith Laboratory#k. Just let me know when you're ready.") then
		npc:sayOk("Don't keep him waiting too long, yeah?")
		return
	end
	if quest:start() then
		user:warp(jett.field.masterForge)
	end
	npc:sayOk("Hold on, you can't go just yet.")
end

-- Kyrin of the Nautilus (53256), a talk quest Kyrin passes without the bulb
local function welcomeAboard(npc: Npc, user: User, quest: Quest): boolean
	npc:sayNext("You'll have to hoist your own sails if you want to get the respect of the crew.")
	npc:sayNextPrev("And you're not going to get ANYWHERE without my help, so I hope you don't mind taking orders.")
	if not npc:askYesNo("You ready to start pulling your weight around here?") then
		npc:sayOk("You'll need my help to get adjusted to Maple World.")
		return false
	end
	advancement.completeTalkQuest(user, quest.id, npc.id)
	return true
end

-- Henesys, Here I Come! (2683): its act 0 transferField to the Bowman Instructional School
local function offerHenesys(npc: Npc, user: User, quest: Quest)
	if quest.state == jett.kStarted then
		if npc:askYesNo("Athena Pierce is still waiting for you in Henesys. Want a lift to the #bBowman Instructional School#k?") then
			user:warp(jett.field.bowmanSchool)
		end
		return
	end
	npc:sayNext("Hm... I know just the person you need to see.")
	if not npc:askAccept("Athena Pierce is the Bowman Instructor in Henesys. She's admired by all for her selfless ways and her wisdom. Heck, she's helped me out of a jam more than once. She'll do right by you.\r\nGood luck out there, yeah?") then
		npc:sayOk("Maybe you just need to take a deep breath first.")
		return
	end
	if quest:start() then
		user:warp(jett.field.bowmanSchool)
	end
	npc:sayOk("Hold on, you can't go just yet.")
end

local function kyrinFirstJob(npc: Npc, user: User, greeting: string)
	if user.level >= jett.secondJobLevel then
		local blacksmith = user:quest(jett.quest.greatBlacksmith)
		if blacksmith.state == jett.kNotStarted then
			jett.offerGreatBlacksmith(npc, user, blacksmith)
			return
		end
		if not jett.isCompleted(user, jett.quest.enhancingBrokenCore) then
			sendToForge(npc, user)
			return
		end
		npc:sayOk(greeting)
		return
	end
	if user.level < jett.introLevel then
		npc:sayOk(greeting)
		return
	end
	local intro = user:quest(jett.quest.kyrinOfNautilus)
	if intro.state ~= jett.kCompleted and not welcomeAboard(npc, user, intro) then
		return
	end
	local henesys = user:quest(jett.quest.henesys)
	if henesys.state == jett.kStarted or (henesys.state == jett.kNotStarted and henesys:canStart()) then
		offerHenesys(npc, user, henesys)
		return
	end
	npc:sayOk(`{greeting} Come back when you reach level #b{jett.secondJobLevel}#k. I may have news about your core by then.`)
end

-- Kyrin (1090000) for a Jett: the Nautilus welcome, Henesys, then the way to Thunderhammer
function jett.atKyrin(npc: Npc, user: User, greeting: string)
	local job = user.job
	if job == jett.job.jett1 then
		kyrinFirstJob(npc, user, greeting)
		return
	end
	if job == jett.job.jett2 and user.level >= jett.thirdJobLevel and not jett.isCompleted(user, jett.quest.crackedCore) then
		sendToForge(npc, user)
		return
	end
	if job == jett.job.jett3 and user.level >= jett.secretTradeLevel and user:questState(jett.quest.secretTrade) == jett.kNotStarted then
		npc:sayOk(`Word is #b#p{jett.npc.han}##k in #b#m{jett.field.magatia}##k is looking for someone discreet. Might have something to do with your core.`)
		return
	end
	npc:sayOk(greeting)
end

-- Enhancing the Core (53237) at Thunderhammer: accepting sends the user to the Blue Ore Cave
function jett.offerBlueOre(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kNotStarted or not quest:canStart() then
		return
	end
	npc:sayNext("A broken core? Ha! The harder a task is, the more I want to complete it. But not even I can work miracles with my bare hands.")
	npc:sayNextPrev(`Bring me #b{jett.oreCount} #t{jett.item.blueOre}##k. The #o{jett.mob.swashbuckler}#s in the #b#m{jett.field.blueOreCave}##k have been hoarding it.`)
	if not npc:askAccept("Shall I send you to the cave?") then
		npc:sayOk("No Blue Ore? Come now! Where's your sense of scientific adventure? The future of discovery lies before us!")
		return
	end
	if quest:start() then
		user:warp(jett.field.blueOreCave)
	end
	npc:sayOk("Hold on, you can't go just yet.")
end

-- Enhancing the Broken Core (53238): the Blue Ore buys job 570, the second fragment and the Gaussfield Mark 2
function jett.enhanceBrokenCore(npc: Npc, user: User, quest: Quest)
	if quest.state == jett.kCompleted or user.job ~= jett.job.jett1 then
		return
	end
	local ready = if quest.state == jett.kNotStarted then quest:canStart() else user:hasItem(jett.item.blueOre, jett.oreCount)
	if not ready then
		npc:sayOk("The core is so... sad. It's nowhere near its full potential.")
		return
	end
	npc:sayNext("Hold still. A little Blue Ore, a dash of lightning, and one experimental barrier...")
	if not jett.advance(npc, user, quest, jett.job.jett2, 1352301, { [jett.item.blueOre] = -jett.oreCount }) then
		return
	end
	npc:sayOk(`Your core is brimming with power! I made you a #b#t{jett.gun[jett.job.jett2]}##k while I was at it. Come back when the core starts acting up again.`)
end

-- Cracked Core (53239) at Thunderhammer: accepting sends the user to the Blast Furnace
function jett.offerFireOre(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kNotStarted or not quest:canStart() then
		return
	end
	npc:sayNext("Your core is cracked! Using it so much in your adventures must have damaged it.")
	npc:sayNextPrev(`Blue Ore won't cut it this time. I need #b{jett.oreCount} #t{jett.item.fireOre}##k from the #o{jett.mob.furnaceFerret}#s in the #b#m{jett.field.blastFurnace}##k.`)
	if not npc:askAccept("Brave enough to face the heat? I'll send you there.") then
		npc:sayOk("Your core won't fix itself, you know.")
		return
	end
	if quest:start() then
		user:warp(jett.field.blastFurnace)
	end
	npc:sayOk("Hold on, you can't go just yet.")
end

-- The end of Cracked Core (53239): the Fire Ore buys job 571, the third fragment and the Gaussfield Mark 3
function jett.restoreCrackedCore(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kStarted or user.job ~= jett.job.jett2 then
		return
	end
	if not user:hasItem(jett.item.fireOre, jett.oreCount) then
		npc:sayOk(`Bring me #b{jett.oreCount} #t{jett.item.fireOre}##k from the #b#m{jett.field.blastFurnace}##k.`)
		return
	end
	npc:sayNext("Fire Ore! Now we're talking. Stand back, this is going to get hot...")
	if not jett.advance(npc, user, quest, jett.job.jett3, 1352302, { [jett.item.fireOre] = -jett.oreCount }) then
		return
	end
	npc:sayOk(`The core has been fully restored, and it's even more powerful than before! Take this #b#t{jett.gun[jett.job.jett3]}##k too. Now go find Burke and set the record straight!`)
end

-- Secret Trade Request (53242) at Han the Broker
function jett.offerSecretTrade(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kNotStarted or not quest:canStart() then
		return
	end
	npc:sayNext("Psst. Over here. I have a request from a client who values... discretion.")
	if not npc:askAccept("They want a #bMatter Disassembler#k built, and the recipe calls for some rather specific materials. Will you gather them for me? Quietly?") then
		npc:sayOk("Hm. Come back if you change your mind.")
		return
	end
	if not quest:start() then
		npc:sayOk("You cannot take this request right now.")
		return
	end
	npc:sayNext(`Can you bring #b{jett.materialCount}#k of the following? I need #b#t{jett.item.bubblingDoll}##k, #b#t{jett.item.cheapPart}##k, and #b#t{jett.item.brokenPart}##k for the recipe.`)
	npc:sayOk(`#b#t{jett.item.bubblingDoll}##k, #b#t{jett.item.cheapPart}##k, and #b#t{jett.item.brokenPart}##k can be obtained from #r#o4110300##k, #r#o4110301##k, and #r#o5110301##k, respectively.`)
end

-- Some Assembly Required (53243) at Bedin: the materials buy the Matter Disassembler, QR 53270 opens 53244
function jett.finishAssembly(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kStarted then
		return
	end
	local count = jett.materialCount
	local items = {
		[jett.item.bubblingDoll] = -count,
		[jett.item.cheapPart] = -count,
		[jett.item.brokenPart] = -count,
		[jett.item.matterDisassembler] = 1,
	}
	if not user:hasItem(jett.item.bubblingDoll, count) or not user:hasItem(jett.item.cheapPart, count) or not user:hasItem(jett.item.brokenPart, count) then
		npc:sayOk(`Han's materials, where are they? I need #b{count}#k each of #b#t{jett.item.bubblingDoll}##k, #b#t{jett.item.cheapPart}##k and #b#t{jett.item.brokenPart}##k.`)
		return
	end
	if not user:canExchange(items) then
		npc:sayOk("Make room in your Etc inventory first.")
		return
	end
	npc:sayNext("So Han sent you with the materials. The magical formula is so difficult... but for you, I'll manage.")
	if not quest:complete() then
		return
	end
	user:exchange(items)
	user:quest(jett.quest.assemblyRecord):setRecord(jett.recordDone)
	npc:sayOk(`Here is the #b#t{jett.item.matterDisassembler}##k. Take it to #b#p{jett.npc.han}##k in #b#m{jett.field.magatia}##k, and don't drop it!`)
end

-- Burke's Message (2430752): reading it sets QR 53250, which the Suspicious Letter (53249) end demands
function jett.readBurkesMessage(user: User)
	local burke = user:speaker(jett.npc.burke)
	burke:sayNext("#b(The letter bears no name, only the seal of a travelling alchemist. It reads...)#k")
	burke:sayOk(`Your core is not safe, and neither are you. If you want the truth, find the alchemist who carried this letter.`)
	user:quest(jett.quest.letterRecord):setRecord(jett.recordDone)
end

-- The end of Suspicious Letter (53249) at Bart, once the letter was read
function jett.finishSuspiciousLetter(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kStarted or user:quest(jett.quest.letterRecord).record ~= jett.recordDone then
		return
	end
	npc:sayNext("So? Who's it from?")
	npc:sayNextPrev(`That seal... That's #b#p{jett.npc.eurek}##k's! The alchemist came by the Nautilus with it, and he was headed towards #b#m{jett.field.leafre}##k.`)
	if not quest:complete() then
		return
	end
	if user:hasItem(jett.item.burkesMessage) then
		user:removeItem(jett.item.burkesMessage)
	end
	npc:sayOk("If you hurry, you might be able to catch him.")
end

-- Tracking Down the Sender (53251) at Eurek: accepting leads the user into its own Black Barrier Cave
function jett.offerTrackingSender(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kNotStarted or not quest:canStart() then
		return
	end
	npc:sayNext("A letter? Ah, yes. A man in a dark cloak paid me to carry it to the Nautilus.")
	if not npc:askAccept("I saw him by a strange black barrier not far from here. I can take you there, if you dare.") then
		npc:sayOk("Suit yourself. He did not look like a patient man.")
		return
	end
	if not quest:start() then
		npc:sayOk("Hold on, you can't go just yet.")
		return
	end
	user:createInstance(jett.event.barrier, jett.field.barrierCave)
end

-- Eurek again while 53251 is open and Burke not yet met: back into the cave
function jett.returnToBarrier(npc: Npc, user: User): boolean
	if not jett.isStarted(user, jett.quest.trackingSender) or user:questState(jett.quest.powerUp) ~= jett.kNotStarted then
		return false
	end
	if npc:askYesNo("Lost him already? I can take you back to the black barrier.") then
		user:createInstance(jett.event.barrier, jett.field.barrierCave)
	end
	return true
end

-- Map.wz 552000074 directionInfo node 0 (q53253_potal), where Burke waits
jett.burkeNodeX = 902

-- Holds the input until Burke's node, walking whichever way it lies
function jett.walkToBurke(user: User)
	direction.begin(user, { lock = false })
	user:forcedInput(if user.x > jett.burkeNodeX then "left" else "right")
end

-- The end of Baroq's Bunny Battlers (53252): Baroq leaves, the user walks on to Burke
function jett.finishBunnyBattlers(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kStarted or user.job ~= jett.job.jett3 then
		return
	end
	if not quest:canComplete() then
		npc:sayOk(`Get 'em, boys! Nobody takes Burke's bait and walks out of here!`)
		return
	end
	npc:sayNext("Ugh... Burke never said you'd be this strong...")
	if not quest:complete() then
		return
	end
	npc:sayOk("Fine! Go find your precious Burke. He's past the barrier... if he's still breathing.")
	local baroq = user.field:findNpc(jett.npc.baroq)
	if baroq ~= 0 then
		user.field:removeNpc(baroq)
	end
	jett.walkToBurke(user)
end

-- Power Up (53253) at Burke, once the core was found: job 572, Jett's Core and the Gaussfield Mark 4
function jett.finishPowerUp(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kStarted or user.job ~= jett.job.jett3 or user.level < jett.fourthJobLevel then
		return
	end
	if quest:getEx(jett.coreFoundKey) ~= jett.recordDone then
		npc:sayOk(`The core is hidden on the #b#m{jett.field.steepHill}##k in Leafre. Go, before the Black Wings find it.`)
		return
	end
	npc:sayNext("You found it. Good... The core answers only to your family's blood. That's why they needed you alive.")
	npc:sayNextPrev("I helped them kill the king. I won't ask you to forgive me. Just take the core, and let it make you whole.")
	if not jett.advance(npc, user, quest, jett.job.jett4, 1352303) then
		return
	end
	npc:sayOk(`#bJett's Core#k is complete, and so are you. Take this #b#t{jett.gun[jett.job.jett4]}##k as well. The Black Wings won't give up on the core... so don't you give up the fight.`)
end

-- Return to Spaceship (5755) at Abbes: the message, then a ride up to the Spaceship Cockpit
function jett.offerReturnToSpaceship(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kNotStarted or not quest:canStart() then
		return
	end
	npc:sayNext("Hey, it's Abbes! Kelm finally rigged the ship's teleporter, so you can come back up here whenever you want.")
	if not npc:askAccept("Come up to the cockpit and he'll show you how it works. Ready?") then
		npc:sayOk("Suit yourself. Kelm's not going anywhere.")
		return
	end
	if not quest:start() then
		npc:sayOk("The teleporter isn't ready for you yet.")
		return
	end
	if user.fieldId ~= jett.field.spaceshipCockpit then
		user:warp(jett.field.spaceshipCockpit)
	end
	npc:sayOk(`Go talk to #b#p{jett.npc.kelm}##k.`)
end

-- The end of Return to Spaceship (5755) at Kelm: the act teaches Return to Spaceship (1227)
function jett.finishReturnToSpaceship(npc: Npc, user: User, quest: Quest)
	if quest.state ~= jett.kStarted or not jett.isJett(user) then
		return
	end
	npc:sayNext("There you are! The teleporter's locked onto your signal now. Took me all week, and three fried salamanders.")
	if not quest:complete() then
		npc:sayOk("Hm, the teleporter won't lock on. Try again in a bit.")
		return
	end
	npc:sayOk("Use #bReturn to Spaceship#k any time, and you'll be right back here in the cockpit.")
end

return jett
