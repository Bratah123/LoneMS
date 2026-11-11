local mercedes = require("lib/mercedes")
local direction = require("lib/direction")
local story = {}
local fields = mercedes.field

local opening = {
    [24041] = "Even a monarch must train. The dummies in the Elven Training Grounds will help me recover my strength.",
    [24051] = "I am the sovereign of the Elves. I will grow stronger, find new allies, and break this curse. I cannot give up on my people!",
    [24063] = "Your Majesty! Danika is ready for duty. The curse has weakened, but the other Elves still need us.",
    [24064] = "Do not worry about me, Your Majesty. I am old, but not so fragile. With the three elders awake, we can try the Rite of Snow.",
    [24065] = "We will combine our power in the Rite of Snow. If the curse has weakened enough, our people will awaken.",
    [24066] = "Your Majesty, the Rite of Snow failed because the Black Mage's power is growing again. We must learn what has happened to his seal.",
    [24071] = "The Black Wings are trying to revive the Black Mage. The Cygnus Knights oppose them, and Aran has returned without memories. Let us go to Elluel together.",
    [24072] = "That spy heard us talking about Mistelteinn. The Black Wings may already be heading for Elluel. Hurry!",
    [24073] = "The Black Wings will return. Take my introduction to Neinheart on Ereve and ask the Cygnus Knights for help protecting Elluel.",
}

function story.start(npc: Npc, user: User, quest: Quest)
    if not mercedes.isMercedes(user) or quest.state == 2 then return end
    npc:sayNext(opening[quest.id] or "We must protect Elluel and discover what the Black Wings are planning.")
    if not mercedes.start(npc, quest) then return end
    if quest.id == 24065 then
        direction.begin(user, { lock = false })
        direction.talk(user, {
            { speaker = 1033101, text = "By the strength of the Elves, let the ice melt!" },
            { speaker = 1033102, text = "The curse remains... We are still too weak, or something is strengthening it." },
            { speaker = 1033100, text = "I will investigate. We cannot abandon our people." },
        })
        direction.finish(user)
    elseif quest.id == 24072 then
        user:createInstance("mercedes_besieged", fields.besieged)
    elseif quest.id == 24073 then
        user:warp(130000000)
    end
    if quest.id == 24041 or quest.id == 24051 or quest.id == 24063 or quest.id == 24064 or quest.id == 24065 then
        quest:complete()
    end
end

local endings = {
    [24040] = "The village is still asleep, but the world outside has changed. I must recover my strength and learn what happened.",
    [24068] = "Your Majesty! After all these years... I never stopped hoping to see you again. I became a Bowman instructor, but I have never forgotten Elluel.",
    [24097] = "Arcon's Blood, from Winston? Thank you for bringing it. I will put it to good use.",
}

function story.finish(npc: Npc, user: User, quest: Quest)
    if not mercedes.isMercedes(user) or not quest:canComplete() then
        npc:sayOk("There is still something you must do before we can continue.")
        return
    end
    npc:sayNext(endings[quest.id] or "We are one step closer to saving our people.")
    mercedes.complete(npc, quest)
end

function story.memory(npc: Npc, user: User, quest: Quest)
    if not mercedes.isMercedes(user) or user.fieldId ~= fields.water then return end
    if not mercedes.start(npc, quest) then return end
    npc:sayNext("This fountain... I remember Athena playing here before the war. For a moment, it feels as if those peaceful days have returned.")
    user:createInstance("mercedes_memory", fields.memory)
end

function story.memoryEnd(npc: Npc, user: User, quest: Quest)
    if user.fieldId ~= fields.memory then return end
    npc:sayNext("Your Majesty! Look at the water! I promise I'll grow up and become someone you can be proud of.")
    if mercedes.complete(npc, quest) then user:warp(fields.water) end
end

function story.water(user: User)
    if not mercedes.isMercedes(user) then return end
    if user:quest(24077).state == 1 then
        user:createInstance("mercedes_occupied", fields.occupied)
    end
    local quest = user:quest(24069)
    if quest.state ~= 2 and (quest.state == 1 or quest:canStart()) then
        story.memory(user:speaker(1033220), user, quest)
    end
end

function story.orchid(user: User)
    if not mercedes.isMercedes(user) or user:quest(24090).state ~= 1 then return end
    if user.instanceId == 0 then
        user:createInstance("mercedes_orchid", fields.orchidFight)
    end
    local quest = user:quest(24091)
    if quest.state == 2 then return end
    local here = user.field
    if here:findNpc(1033230) == 0 then here:spawnNpc(1033230, 710, 18) end
    if quest.state == 0 then
        user:speaker(1033230):sayNext("Mercedes! You survived the curse? How tiresome. The Black Mage will return, and you will not stop us this time!")
        if not quest:start() then return end
    end
    if quest:canComplete() then
        quest:complete()
        user:message("Orchid has retreated. Speak with Moonie and take him home.")
    elseif here:mobCount(9300435) == 0 then
        here:spawnMobs(9300435, 710, 18)
    end
end

function story.rescue(npc: Npc, user: User, quest: Quest)
    if not mercedes.isMercedes(user) or user.fieldId ~= fields.orchidFight then return end
    local fight = user:quest(24091)
    if fight.state == 1 and fight:canComplete() then fight:complete() end
    if not quest:canComplete() then
        npc:sayOk("Please help! Orchid is still here!")
        return
    end
    npc:sayNext("Your Majesty! I knew you would come. Please take me back to Elluel!")
    if quest:complete() then user:warp(fields.elluel) end
end

function story.cutie(npc: Npc, user: User)
    if not mercedes.isMercedes(user) or user.fieldId ~= fields.puppet or user:quest(24088).state ~= 1 then return end
    if user.field:mobCount(9300434) > 0 then
        npc:sayOk("Help! Please defeat the puppets first!")
        return
    end
    npc:sayNext("Thank you! But I'm not an Elf. They tricked you! You should ask Le Tierre where the real prisoner is.")
    mercedes.mark(user, 24096)
    user:warp(310050000)
end

function story.npcTalk(npc: Npc, user: User): boolean
    if not mercedes.isMercedes(user) then return false end
    local ids = {
        [1032106] = { 24047, 24048 },
        [1032100] = { 24048, 24049 },
        [1032101] = { 24049, 24050 },
        [1032112] = { 24050, 24052 },
        [1012111] = { 24052, 24060, 24061, 24056, 24059 },
        [1022006] = { 24056, 24057, 24058, 24097 },
        [1022002] = { 24097, 24080, 24081 },
        [1032104] = { 24059, 24053, 24054, 24055, 24067, 24068 },
        [1101002] = { 24073, 24074, 24098, 24104 },
        [1101000] = { 24074, 24104 },
        [2154002] = { 24088, 24090 },
        [2152004] = { 24089 },
        [1033224] = { 24079 },
        [1033226] = { 24082 },
        [1033229] = { 24087 },
        [1012100] = { 24068, 24070, 24071, 24072, 24075, 24080, 24081, 24085, 24092 },
        [1033100] = { 24062, 24065, 24066, 24067, 24072, 24076, 24092, 24030 },
        [1033101] = { 24063, 24100 },
        [1033102] = { 24064, 24076, 24077, 24078 },
        [1033232] = { 24073 },
        [1033106] = { 24101 },
        [1033107] = { 24086, 24098 },
        [1033109] = { 24099 },
        [1033240] = { 24030, 24031 },
        [1033227] = { 24082, 24083, 24084 },
        [1033221] = { 24069 },
        [1033231] = { 24090 },
    }
    local list = ids[npc.id]
    if list == nil then return false end
    for _, id in list do
        local quest = user:quest(id)
        if quest.state == 1 and quest:canComplete(npc.id) then
            if id == 24031 then
                require("lib/mercedes_advancement").mount(npc, user, quest)
            elseif id == 24069 then
                story.memoryEnd(npc, user, quest)
            elseif id == 24090 then
                story.rescue(npc, user, quest)
            elseif id == 24068 then
                story.finish(npc, user, quest)
            else
                quest:complete(npc.id)
            end
            return true
        elseif quest.state == 0 and quest:canStart(npc.id) then
            if opening[id] ~= nil then
                story.start(npc, user, quest)
            elseif npc:askAccept(`Will you undertake #b{quest.name}#k?`) then
                quest:start(npc.id)
            end
            return true
        end
    end
    if npc.id == 1012100 and user:quest(24072).state == 1 and user:quest(24072).record ~= "1" then
        user:createInstance("mercedes_besieged", fields.besieged)
    end
    if npc.id == 1033231 and user:quest(24090).state == 1 then
        story.rescue(npc, user, user:quest(24090))
        return true
    end
    npc:sayOk("The Elves will endure. We must protect our people and stand together against the Black Wings.")
    return true
end

return story
