--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act2_common")

local F = common.field
local N = common.npc
local K = common.scene

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
}

local titleMs = 3000
local viewMs = 1500
local chapterCreateGapMs = 3000
local balloonSeconds = 3
local boardingHint = "The Lumiere is boarding at the Ereve pier. Walk left along the pier to go aboard."

local farewellNext: { [number]: number } = {
	[F.evanYard] = F.evanLivingRoom,
	[F.evanLivingRoom] = F.evanYardAfter,
	[F.resistanceSquare] = F.resistanceQuiet,
	[F.dualRoom] = F.dualRoomAfter,
}

local function between(job: number, low: number, high: number): boolean
	return job >= low and job <= high
end

local function isZero(job: number): boolean
	return between(job, 10000, 10112)
end

local function isKaiser(job: number): boolean
	return job == 6000 or between(job, 6100, 6112)
end

local function isMihile(job: number): boolean
	return between(job, 5000, 5112)
end

local function farewellOf(job: number): number
	local group = job // 100
	if between(job, 1000, 1512) or isMihile(job) then
		return F.farewellCygnus
	elseif job == 2001 or group == 22 then
		return F.evanYard
	elseif job == 2003 or group == 24 then
		return F.farewellPhantom
	elseif job == 2004 or group == 27 then
		return F.lumiYard
	elseif job == 3001 or group == 31 then
		return F.demonYard
	elseif between(job, 3000, 3712) then
		return F.resistanceSquare
	elseif between(job, 430, 434) then
		return F.dualRoom
	elseif job < 1000 then
		return F.adventurerHill
	end
	return F.farewellCommon
end

local function toBoarding(user: User)
	common.markSeen(user, K.farewell)
	user:message(boardingHint)
	core.go(user, F.boarding)
end

local function moveOn(user: User)
	local nextField = farewellNext[user.fieldId]
	if nextField ~= nil then
		core.go(user, nextField)
		return
	end
	toBoarding(user)
end

local function scene(play: (User) -> ()): (User, Field) -> ()
	return function(user: User, _field: Field)
		if common.seen(user, K.farewell) then
			toBoarding(user)
			return
		end
		common.talk(user)
		play(user)
		common.done(user)
		moveOn(user)
	end
end

local function plain(user: User, npcId: number, text: string)
	core.plain(user, npcId, text)
end

part.enter["farewell_common"] = scene(function(user: User)
	plain(user, N.hawkeye, `Well, look who made it! #b{user.name}#k, the whole Alliance is shipping out today.`)
	if not isKaiser(user.job) then
		plain(user, N.kaiser, "The Black Wings struck my homeland too. I will not stand idle while they build their weapon.")
	end
	if not isZero(user.job) then
		core.say(user, N.beta, 0, "Good luck up there! Alpha says to be careful. ...Okay, he didn't say it, but he meant it.")
	end
	plain(user, N.hawkeye, "The Lumiere is waiting at the boarding pier. Don't keep the Empress waiting!")
end)

part.enter["farewell_signus"] = scene(function(user: User)
	core.say(user, N.cygnus, 0, `#b{user.name}#k, thank you for standing with us. Today the Cygnus Knights sail beside the whole Alliance.`)
	core.say(user, N.neinheart, 0, "Every Knight has their orders. Yours are simple: stay alive, and keep the Black Wings away from the Empress.")
	if not isMihile(user.job) then
		plain(user, N.mihile, "The rest of the Knights will hold the rear. Go on ahead.")
	end
	plain(user, N.hawkeye, "Ha! Don't hog all the glory this time.")
	core.say(user, N.cygnus, 1, "Let us go. The Lumiere is waiting at the boarding pier.")
end)

part.enter["farewell_phantom"] = scene(function(user: User)
	common.spawn(user, N.phantomCygnus, -2200, -272)
	core.me(user, "(The view of Ereve from up here hasn't changed in all these years.)")
	core.say(user, N.cygnus, 0, "I thought I would find you here, Phantom. You always did like to watch from a distance.")
	core.me(user, "A thief likes to see every exit. ...Even a retired one.")
	core.say(user, N.cygnus, 1, "Aria would have wanted us to face this together. Will you sail with the Alliance?")
	core.me(user, "For her? I'd sail anywhere. Lead the way, Empress.")
end)

part.enter["farewell_evan"] = scene(function(user: User)
	common.spawn(user, N.utah, -1500, 35)
	plain(user, N.utah, "You're really going? On a ship that flies through the sky?")
	core.me(user, "The Alliance needs every hero it can get. Mir and I will be fine.")
	plain(user, N.utah, "Fine, fine. But Mom's waiting inside. Say goodbye properly, or she'll never let you hear the end of it.")
end)

part.enter["farewell_evan2"] = scene(function(user: User)
	common.spawn(user, N.anna, 100, 35)
	plain(user, N.anna, "There you are! I packed you a lunch. And some extra for that dragon of yours.")
	core.me(user, "Mom, it's an airship, not a picnic...")
	plain(user, N.anna, "Then eat it on the airship. Come home safe, sweetheart. That's all I ask.")
end)

part.enter["farewell_evan3"] = scene(function(user: User)
	core.me(user, "(Ready, Mir? The Lumiere won't wait for us.)")
	core.me(user, "(Farm, family, dragon... this time I'm fighting for all of it.)")
end)

part.enter["farewell_lumi"] = scene(function(user: User)
	common.spawn(user, N.lania, -50, 24)
	plain(user, N.lania, "You're leaving again... I know. I saw the airships over Ellinia this morning.")
	core.me(user, "I'll come back. I promise.")
	plain(user, N.lania, "The light inside you always finds its way home. I'll keep a candle in the window until it does.")
end)

part.enter["farewell_demon"] = scene(function(user: User)
	common.spawn(user, N.mastema, 200, 95)
	core.me(user, "(The old homestead... nothing left but ash.)")
	plain(user, N.mastema, "I knew you would come here before you left. You always do.")
	core.me(user, "This is where the Black Mage's men took everything from me.")
	plain(user, N.mastema, "And now the Black Wings want to finish what he started. The Alliance sails tonight. Make them pay.")
end)

part.enter["farewell_resistance"] = scene(function(user: User)
	core.say(user, N.claudine, 0, "Listen up, everyone. The Alliance fleet sails today, and the Resistance sails with it.")
	core.say(user, N.checky, 0, "About time we hit the Black Wings somewhere other than Edelstein!")
	core.say(user, N.belle, 0, "Remember, the Lumiere belongs to all of us. No picking fights with the Cygnus Knights.")
	core.say(user, N.brighton, 0, "...No promises.")
	core.say(user, N.claudine, 1, `#b{user.name}#k, a word before you go.`)
end)

part.enter["farewell_resistance2"] = scene(function(user: User)
	common.spawn(user, N.claudine, 60, -90)
	core.say(user, N.claudine, 0, "The Black Wings ran Edelstein for years. You've seen what they do to the people they rule.")
	core.say(user, N.claudine, 2, "Whatever they're building up in the sky, it must never reach Maple World. I'm counting on you.")
	core.me(user, "Leave it to me.")
end)

part.enter["farewell_dual"] = scene(function(user: User)
	plain(user, N.ladySyl, "The Alliance has asked the Dual Blades to sail with them. I want you on that ship.")
	plain(user, N.ryden, "Hmph. Try not to embarrass the Secret Garden out there.")
	plain(user, N.ladySyl, "Ryden. ...Everyone, leave us for a moment.")
end)

part.enter["farewell_dual2"] = scene(function(user: User)
	common.spawn(user, N.ladySyl, 688, 56)
	plain(user, N.ladySyl, "You've grown so much since the day you first took up your blades.")
	plain(user, N.ladySyl, "The Black Wings are cunning. Trust your allies, and trust your own eyes above all. Now go.")
	core.me(user, "Yes, my lady.")
end)

part.enter["farewell_adv"] = scene(function(user: User)
	common.spawn(user, N.sugar, 520, 545)
	common.spawn(user, N.tess, 600, 545)
	common.spawn(user, N.rondo, 680, 545)
	plain(user, N.sugar, "We heard you're going to fight on a giant flying ship! That's so cool!")
	plain(user, N.tess, "Everyone on Maple Island always knew you'd be a hero.")
	plain(user, N.rondo, "Bring us back a souvenir! Something from the Black Wings! ...Something that doesn't explode.")
	core.me(user, "(It feels like yesterday I left Maple Island. Time to make them proud.)")
end)

local function routeStoryCopy(user: User, portal: Portal, from: number, to: number)
	if user.fieldId ~= from then
		portal:refuse()
		return
	end
	core.go(user, to)
end

part.portal["evanGarden0"] = function(user: User, portal: Portal)
	if user.fieldId == F.evanYardAfter then
		toBoarding(user)
		return
	end
	routeStoryCopy(user, portal, F.evanYard, F.evanLivingRoom)
end

part.portal["evanlivingRoom"] = function(user: User, portal: Portal)
	routeStoryCopy(user, portal, F.evanLivingRoom, F.evanYardAfter)
end

part.portal["laniaDoor"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.lumiYard then
		portal:refuse()
		return
	end
	toBoarding(user)
end

local cheers: { [string]: { npc: string, text: string } } = {
	["350020023_col"] = { npc = "Cheering crowd", text = "For Maple World! Go get 'em!" },
	["350020023_col2"] = { npc = "Cygnus Soldier", text = "Give the Black Wings one from me!" },
	["350020023_col3"] = { npc = "Resistance Soldier", text = "The Lumiere's about to cast off! Hurry!" },
}

for name, cheer in cheers do
	part.portal[name] = function(user: User, _portal: Portal)
		if name == "350020023_col" then
			common.sound(user, "victoryshout")
		end
		user:balloonMessage(`{cheer.npc}: {cheer.text}`, balloonSeconds)
	end
end

part.portal["350020023_west"] = function(user: User, _portal: Portal)
	common.markSeen(user, K.farewell)
	common.markSeen(user, K.boarded)
	core.go(user, F.departure)
end

local function departure(user: User)
	common.lock(user)
	user:delay(viewMs)
	core.still(user, "act2op1", titleMs)
	user:delay(titleMs)
	core.still(user, "act2op2", titleMs)
	user:delay(titleMs)
	user:monologue("\r\n\r\nThe airship Lumiere, pride of the Maple Alliance, rose above Ereve.")
	user:monologue("\r\nCygnus Knights, Resistance fighters and heroes of every land sailed on one deck,", false)
	user:monologue("\r\nbound for the Black Wings and the weapon they called #rBlack Heaven#k.", true)
	common.markSeen(user, K.departed)
	core.go(user, F.view)
end

part.enter["enter_350020090"] = function(user: User, _field: Field)
	if not common.seen(user, K.farewell) then
		core.go(user, farewellOf(user.job))
		return
	end
	if not common.seen(user, K.boarded) then
		user:message(boardingHint)
		core.go(user, F.boarding)
		return
	end
	if common.seen(user, K.departed) then
		core.go(user, F.view)
		return
	end
	departure(user)
end

part.enter["enter_350020091"] = function(user: User, _field: Field)
	common.lock(user)
	user:delay(chapterCreateGapMs)
	user:monologue("\r\n\r\nHigh above the clouds, the Lumiere set course for the front.", true)
	common.next(user, "sail")
end

part.npc["nineHeart"] = function(_npc: Npc, user: User)
	core.sayLast(user, N.neinheart, 0, "This deck is not part of today's route. Report to the Conference Room of the Alliance if you have lost your way.")
end

part.portal["35003100_east"] = function(user: User, portal: Portal)
	user:message("This part of the Lumiere is closed.")
	portal:refuse()
end

return part
