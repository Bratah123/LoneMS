--!strict
-- The Hall of Fame statues (Npc.wz imitate, script rank_user): the String.wz d0 / n0 greeting of a level 200 character
local greetings: { [number]: string } = {
	[9901000] = "Hello! I finally reached level 200 after many trials and challenges. If you work hard, you can reach it, too. Good luck!",
}

npc:sayOk(greetings[npc.id] or `My name is #p{npc.id}# and I've reached level 200.`)
