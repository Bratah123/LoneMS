type DialogOptions = {
    noEsc: boolean?,
    noEnter: boolean?,
    playerSpeaks: boolean?,
    flip: boolean?,
    boxChat: boolean?,
    color: number?,
}

-- Shop file [[tab]] names (data/shop), from game::shop::kShopTabNames
type ShopTabName = "equip" | "use" | "setup" | "etc" | "recipe" | "scroll" | "special" | "8th_year" | "button" | "ticket" | "material" | "maple" | "homecoming" | "core" | "core_2" | "lunar_new_year" | "joe_joe" | "hermoninny" | "little_dragon" | "ika" | "captain_finger" | "equip_2"

declare class Field
    channelId: number
    encounterCleared: boolean
    encounterRunning: boolean
    fieldLimit: number
    forcedReturn: number
    id: number
    name: string
    returnMap: number
    town: boolean
    function areaUsers(self): { [string]: { number } }
    function blowWeather(self, itemId: number, text: string): ()
    function clearGun(self): ()
    function clearObstacleAtoms(self): ()
    function createObstacleAtoms(self, atoms: { { type: number, x: number, y: number, speed: number, speedFactor: number, radius: number, damagePercent: number, delay: number, distance: number, angle: number } }): ()
    function debuffObjOff(self): ()
    function debuffObjOn(self, objects: { { tag: string, effect: string, kind: number, seconds: number } }): ()
    function dropItemAt(self, itemId: number, x: number, y: number, count: number?): boolean
    function dropMesoAt(self, meso: number, x: number, y: number): boolean
    function escortIndex(self, mobId: number): number
    function escortMinTime(self): number
    function escortReturn(self, mobId: number, index: number): boolean
    function escortSay(self, mobId: number, text: string, ms: number?): boolean
    function escortState(self, mobId: number): { index: number, count: number, node: number, stopped: boolean, stopLeftMs: number, arrived: boolean, x: number, y: number }?
    function findNpc(self, templateId: number): number
    function itemDroppers(self, itemId: number): { globals: { { minLevel: number, maxLevel: number, min: number, max: number, chance: number, questId: number } }, mobs: { { id: number, name: string, level: number, min: number, max: number, chance: number, questId: number } }, totalMobs: number }
    function mobCount(self, mobId: number?): number
    function mobDrops(self, templateId: number): { meso: { min: number, max: number, chance: number, piles: number }?, items: { { id: number, name: string, min: number, max: number, chance: number, questId: number, global: boolean } } }?
    function mobStats(self, templateId: number): { id: number, name: string, level: number, maxHp: number, maxMp: number, exp: number, baseExp: number, expRate: number, maplePoints: number, pad: number, mad: number, pdd: number, mdd: number, pdr: number, mdr: number, acc: number, eva: number, speed: number, pushed: number, hpRecovery: number, mpRecovery: number, fixedDamage: number, boss: boolean, undead: boolean, firstAttack: boolean, bodyAttack: boolean, invincible: boolean, buffed: boolean, elemAttr: string }?
    function mobs(self): { { id: number, name: string, level: number, boss: boolean } }
    function multiStageGauge(self): (number, number, number)
    function npcAction(self, objectId: number, action: string, repeatMs: number?): boolean
    function npcEmotion(self, objectId: number, emotion: number, durationMs: number): boolean
    function npcEnable(self, templateId: number, enabled: boolean): boolean
    function npcFlip(self, objectId: number, facing: string): boolean
    function npcMove(self, objectId: number, direction: string, distance: number, speed: number): boolean
    function npcResetAction(self, objectId: number): boolean
    function npcShow(self, objectId: number, view: boolean, nameTag: boolean?): boolean
    function openCookRecipes(self, characterId: number, dish: number, mobs: { number }): boolean
    function openCookTaste(self, characterId: number, target: number): boolean
    function reactorByName(self, name: string): Reactor?
    function removeMobs(self, mobId: number): number
    function removeNpc(self, objectId: number): boolean
    function searchDropItems(self, query: string): ({ { id: number, name: string } }, number)
    function setFootholdOff(self, footholdId: number, off: boolean): boolean
    function setGun(self, name: string, cameraInfo: string, ammo: number, mobCount: number, delayMs: number, rect: { left: number, top: number, right: number, bottom: number }, goal: number?): number
    function setMobRespawn(self, on: boolean): ()
    function setMultiStage(self, stage: number): boolean
    function setMultiStageGauge(self, max: number): boolean
    function setReactorState(self, name: string, state: number): boolean
    function setRespawnTemplates(self, templateIds: { number }): boolean
    function setSpawnRect(self, left: number, top: number, right: number, bottom: number, on: boolean): boolean
    function setTaggedObjectVisible(self, tag: string, visible: boolean, smooth: boolean?): boolean
    function showMultiStageReward(self, characterId: number, kind: string, exp: number, itemId: number): boolean
    function signalEncounter(self, signal: number, value: number?): boolean
    function signalMob(self, templateId: number, signal: number, value: number?): boolean
    function spawnBlackMob(self, mobId: number, x: number, y: number): number?
    function spawnMobWith(self, mobId: number, x: number, y: number, options: { maxHp: number?, level: number? }?): number?
    function spawnMobs(self, mobId: number, x: number, y: number, count: number?): { number }
    function spawnNpc(self, templateId: number, x: number, y: number, options: { flip: boolean?, hide: boolean?, exact: boolean? }?): number
    function spawnReactor(self, templateId: number, x: number, y: number, flip: boolean?): number
    function startEncounter(self): boolean
    function startEscort(self, mobId: number, route: { start: number?, finish: number?, random: boolean? }?): number
    function taggedObjectVisible(self, tag: string): boolean
    function teleportMobToPoint(self, mobId: number, point: number?): boolean
    function users(self): { { id: number, x: number, y: number, alive: boolean } }
    function weatherNotice(self, text: string, type: number, ms: number): ()
    function witchtowerScore(self, score: number): ()
end

declare class Instance
    encounterCleared: boolean
    encounterRunning: boolean
    entryField: number
    id: number
    name: string
    returnField: number
    stage: number
    state: { [string]: any }
    userCount: number
    function applyItemEffect(self, characterId: number, itemId: number): boolean
    function cancelTimer(self, name: string): boolean
    function clearObstacleAtoms(self, fieldId: number): ()
    function clearStage(self): boolean
    function closePortal(self, fieldId: number, name: string): boolean
    function createObstacleAtoms(self, fieldId: number, atoms: { { type: number, x: number, y: number, speed: number, speedFactor: number, radius: number, damagePercent: number, delay: number, distance: number, angle: number } }): ()
    function deaths(self, characterId: number): number
    function defenseResult(self, fieldId: number): { cleared: boolean, waves: number, life: number }?
    function fail(self, reason: string?): boolean
    function field(self, fieldId: number): Field?
    function fieldEffect(self, fieldId: number, kind: string, path: string): ()
    function finish(self): ()
    function forfeitQuest(self, characterId: number, questId: number): boolean
    function gainExp(self, characterId: number, exp: number): (boolean, number)
    function gainExpPercent(self, characterId: number, percent: number): boolean
    function gainPartyExp(self, exp: number, fieldId: number?): ()
    function gainPartyExpPercent(self, percent: number, fieldId: number?): ()
    function giveItem(self, characterId: number, itemId: number, count: number, toRewardBox: boolean?): boolean
    function isLeader(self, characterId: number): boolean
    function itemCount(self, characterId: number, itemId: number): number
    function killCount(self, characterId: number): number
    function level(self, characterId: number): number
    function livesLeft(self, characterId: number): number
    function members(self): { number }
    function message(self, characterId: number, text: string): ()
    function mobCount(self, fieldId: number, mobId: number?): number
    function npcShow(self, fieldId: number, templateId: number, view: boolean): boolean
    function openPortal(self, fieldId: number, name: string): ()
    function questEx(self, characterId: number, questId: number, key: string): string
    function questRecord(self, characterId: number, questId: number): string
    function questState(self, characterId: number, questId: number): number
    function removeMobs(self, fieldId: number): number
    function resetObjects(self, fieldId: number): ()
    function resetStage(self): boolean
    function screenEffect(self, fieldId: number, path: string): ()
    function setObjectState(self, fieldId: number, name: string, state: number): boolean
    function setQuestEx(self, characterId: number, questId: number, key: string, value: string): boolean
    function setQuestExFor(self, quest: number, key: string, value: string, gate: number?): number
    function setQuestRecord(self, characterId: number, questId: number, value: string): boolean
    function setReturnField(self, fieldId: number): ()
    function setSessionValue(self, key: string, value: string): ()
    function setTimeLimit(self, seconds: number): ()
    function setTimer(self, name: string, seconds: number): boolean
    function shooterAddBattery(self, characterId: number, kind: number, charges: number?): boolean
    function shooterAddHeart(self, characterId: number): boolean
    function shooterClear(self, characterId: number): boolean
    function shooterEnd(self, characterId: number): ()
    function shooterFail(self, characterId: number): boolean
    function shooterLevelUp(self, characterId: number): boolean
    function shooterReady(self, characterId: number, stage: number, boss: boolean): boolean
    function shooterState(self, characterId: number): { hearts: number, level: number, stage: number }?
    function spawnMobs(self, fieldId: number, mobId: number, x: number, y: number, count: number?): { number }
    function spawnReactor(self, fieldId: number, templateId: number, x: number, y: number, flip: boolean?): number
    function startDefense(self, fieldId: number): boolean
    function startEncounter(self): boolean
    function staticScreenMessage(self, characterId: number, text: string): ()
    function takeItem(self, characterId: number, itemId: number, count: number): number
    function warp(self, characterId: number, fieldId: number, portal: number?): ()
    function warpAll(self, fieldId: number, portal: number?): ()
end

declare class Item
    count: number
    id: number
    name: string
    position: number
    function masterySkills(self, masterLevel: number, requiredLevel: number): {number}
    function openLottery(self, entries: { { item: number, last: number?, count: number?, weight: number, levels: { number }? } }): boolean
    function togglePetVac(self): ()
    function useMasteryBook(self, skill: number, masterLevel: number, requiredLevel: number): boolean
end

declare class Npc
    id: number
    function askAccept(self, text: string, options: DialogOptions?): boolean
    function askAcceptDualIllustration(self, text: string, firstId: number, firstFace: number, secondId: number, secondFace: number): boolean
    function askAcceptIllustration(self, text: string, illustrationId: number, face: number, side: number?): boolean
    function askActionPetEvolution(self, pets: {string}): string
    function askAndroid(self, text: string, candidates: {number}): number
    function askAngelicBuster(self): boolean
    function askAvatar(self, text: string, candidates: {number}): number
    function askAvatarNoEcho(self, text: string, candidates: {number}): number
    function askAvatarRecolor(self, text: string, candidates: {number}): number
    function askAvatarZero(self, text: string, alpha: {number}, beta: {number}): {number}
    function askBoxText(self, text: string, defaultText: string, columns: number, lines: number): string
    function askBoxTextBgImg(self, bgType: number, text: string, defaultText: string, columns: number, lines: number, param376: number, param380: number): string
    function askCustomMixHair(self, text: string, zeroMode: number, mixRatio: number): {number}
    function askCustomMixHairAndProb(self, text: string, zeroMode: number, mixRatio: number): {number}
    function askIcQuiz(self, question: string, hint: string, timeLimit: number): string
    function askMenu(self, text: string, choices: {string}, options: DialogOptions?): number
    function askMenuDualIllustration(self, text: string, firstId: number, firstFace: number, secondId: number, secondFace: number): number
    function askMenuIllustration(self, text: string, illustrationId: number, face: number, side: number?): number
    function askMenuText(self, text: string, options: DialogOptions?): number
    function askMixHair(self, text: string, mixColors: {number}, hair: number): boolean
    function askMixHairExZero(self, text: string, mixColors: {number}, alphaHair: number, betaHair: number): boolean
    function askNumber(self, text: string, default: number, min: number, max: number): number
    function askNumberKeypad(self, result: number): string
    function askPet(self, text: string, pets: {string}): string
    function askPetAll(self, text: string, pets: {string}, flag: boolean?): string
    function askQuiz(self, title: string, problem: string, hint: string, minLength: number, maxLength: number, timeLimit: number): string
    function askScreenShinningStarMsg(self): string
    function askSelectMenu(self, dlgType: number, default: number): number
    function askSlideMenu(self, slideType: number, default: number, buttons: string, selections: {number}): number
    function askSpeedQuiz(self, quizType: number, objectId: number, correct: number, remaining: number, timeLimit: number): string
    function askText(self, text: string, defaultText: string, minLength: number, maxLength: number): string
    function askUnknownAvatar35(self, text: string, candidates: {number}): boolean
    function askUnknownAvatar36(self, text: string, firstSlot: number, first: {number}, secondSlot: number, second: {number}): boolean
    function askUserSurvey(self, surveyType: number, showEndButton: boolean, text: string): string
    function askWeaponBox(self, text: string, echo: number, items: {number}): number
    function askYesNo(self, text: string, options: DialogOptions?): boolean
    function askYesNoDualIllustration(self, text: string, firstId: number, firstFace: number, secondId: number, secondFace: number): boolean
    function askYesNoIllustration(self, text: string, illustrationId: number, face: number, side: number?): boolean
    function openGachapon(self, tab: number?): ()
    function openShop(self, shopId: number?): ()
    function openStoreBank(self): ()
    function openTrunk(self): ()
    function sayDualIllustration(self, text: string, firstId: number, firstFace: number, secondId: number, secondFace: number, prev: boolean?, next: boolean?): boolean
    function sayIllustration(self, text: string, illustrationId: number, face: number, side: number?, prev: boolean?, next: boolean?): boolean
    function sayImage(self, path: string | {string}): ()
    function sayNext(self, text: string, options: DialogOptions?): ()
    function sayNextPrev(self, text: string, options: DialogOptions?): ()
    function sayOk(self, text: string, options: DialogOptions?): ()
    function sayPrev(self, text: string, options: DialogOptions?): ()
    function speaker(self, templateId: number): Npc
    function withinRange(self, horizontal: number, vertical: number): boolean
end

declare class PartyQuest
    isLeader: boolean
    killCount: number
    name: string
    stage: number
    state: { [string]: any }
    function clearStage(self): boolean
    function fail(self, reason: string?): boolean
    function quit(self): boolean
    function signal(self, name: string, ...: number | string): boolean
end

declare class Portal
    field: Field
    id: number
    name: string
    script: string
    targetField: number
    targetName: string
    type: number
    x: number
    y: number
    function refuse(self): ()
end

declare class Quest
    id: number
    name: string
    record: string
    state: number
    function canComplete(self, npc: number?): boolean
    function canStart(self, npc: number?): boolean
    function claimDojangGift(self, itemId: number, count: number, periodDays: number?): boolean
    function complete(self, npc: number?, selection: number?): boolean
    function completeWithoutAct(self): boolean
    function forceComplete(self, npc: number?, selection: number?): boolean
    function forceStart(self, npc: number?, selection: number?): boolean
    function forfeit(self): boolean
    function getEx(self, key: string): string
    function removeEx(self, key: string?): boolean
    function reset(self): boolean
    function setEx(self, key: string, value: string): ()
    function setRecord(self, value: string): ()
    function start(self, npc: number?, selection: number?): boolean
end

declare class Reactor
    action: string
    id: number
    name: string
    quest: number
    state: number?
    x: number
    y: number
    function dropItem(self, itemId: number, count: number?): boolean
end

declare class TheSeed
    function active(self): boolean
    function addPoints(self, points: number): number
    function addTime(self, ms: number): ()
    function bestFloor(self): number
    function bestTime(self): number
    function budgetLeft(self): number
    function checkEntry(self, fromRest: boolean?): string?
    function claimBox(self): string?
    function clearSlot(self, slot: number): boolean
    function elapsedMs(self): number
    function equipPill(self, itemId: number): string?
    function finish(self, reason: string): (boolean, boolean)
    function floor(self): number
    function gate(self, open: boolean): ()
    function heldBox(self): number
    function initSlots(self): ()
    function log(self, floor: number): { seconds: number, kills: number, deaths: number, pills: number }
    function phase(self): string
    function points(self): number
    function remainMs(self): number
    function settle(self): ()
    function showTimer(self): ()
    function slots(self): { number }
    function startPractice(self, floor: number): string?
    function takePoints(self, points: number): boolean
    function unlockSlot(self): string?
end

declare class User
    accountId: number
    allianceGrade: number
    allianceId: number
    allianceMaxGuilds: number
    allianceName: string
    ap: number
    dex: number
    dojangMode: string?
    donationPoint: number
    dressChanged: boolean
    exp: number
    face: number
    fame: number
    fatigue: number
    field: Field
    fieldId: number
    gender: number
    guildGrade: number
    guildId: number
    guildMaxMembers: number
    hair: number
    hp: number
    id: number
    inVoyage: boolean
    innerAbilityLines: number
    instanceId: number
    instanceState: { [string]: any }?
    int: number
    isTester: boolean
    job: number
    level: number
    luk: number
    maplePoint: number
    maxHp: number
    maxMp: number
    money: number
    monsterBookSetName: string
    morph: number
    mp: number
    name: string
    partyLeader: boolean
    partyQuest: PartyQuest?
    seed: TheSeed
    skin: number
    sp: number
    str: number
    subJob: number
    votePoint: number
    voyageReceipt: { destination: number, denaros: number, mesos: number, exp: number, items: number }?
    x: number
    y: number
    function activateMonsterBookSet(self, setId: number): boolean
    function addDonorSlot(self, position: number, sn: string, cost: number): boolean
    function addHonorExp(self, amount: number): boolean
    function albaState(self): { phase: "idle" | "working" | "completed", activity: number, hours: number, special: boolean, items: { { id: number, count: number } } }
    function android(self): { item: number, template: number, gender: number, skin: number, hair: number, face: number, name: string, skins: {number}, hairs: {number}, faces: {number} }?
    function applyItemEffect(self, itemId: number, meso: number): boolean
    function askDirectionInput(self, index: number, timeoutSeconds: number): boolean
    function balloonMessage(self, text: string, seconds: number, options: { width: number?, x: number?, y: number? }?): ()
    function bindDonorSkill(self, key: string, funcKey: number): boolean
    function blind(self, on: boolean, alpha: number, r: number, g: number, b: number, ms: number): ()
    function boCube(self, position: number, sn: string, quotedPrice: number): ({position: number, itemId: number, sn: string, count: number}?, string)
    function boCubePrice(self, itemId: number): number
    function boDiffuse(self, position: number, sn: string): boolean
    function boDiscard(self, position: number, sn: string, count: number): boolean
    function boFuse(self, first: number, firstSn: string, second: number, secondSn: string): number
    function boFusionFee(self, itemId: number): (number, number)
    function boMount(self, equip: number, equipSn: string, nebulite: number, nebuliteSn: string): boolean
    function boSocketFits(self, position: number, sn: string, nebuliteId: number?): boolean
    function bossClears(self, group: string): number
    function bossEntriesLeft(self, group: string): number
    function bossEntryBlocked(self, group: string, withParty: boolean?): string?
    function bossEntryLimit(self, group: string): number
    function bossEntryRefusal(self, group: string, withParty: boolean?): string?
    function bossGradeBlocked(self, group: string, difficulty: number, withParty: boolean?): string?
    function buyDonorEquip(self, itemId: number, price: number, stats: number, attack: number, slots: number?, predecessor: number?, position: number?, sn: string?): boolean
    function buyDonorService(self, key: string, scope: string, cost: number, minutes: number?, currency: string?): boolean
    function buyStarPlanetCafeDrink(self, itemId: number): number
    function buyStoneShield(self): (number?, string)
    function cameraBack(self, speed: number): number
    function cameraMove(self, x: number, y: number, speed: number): number
    function cameraOnNpc(self, templateId: number): boolean
    function cameraOnUser(self): boolean
    function cameraZoom(self, timeMs: number, scale: number, timePos: number, x: number, y: number): number
    function canExchange(self, items: { [number]: number }): boolean
    function canHold(self, itemId: number, count: number?): boolean
    function canPostScreenMessage(self): number
    function cashItemIds(self): {number}
    function cashItemSlots(self): {{itemId: number, tab: number, position: number, sn: string, count: number}}
    function changeAllianceName(self, name: string): string
    function changeBgm(self, path: string, startMs: number?): ()
    function changeGuildName(self, name: string): string
    function checkAllianceCapacity(self): string
    function checkAllianceCreate(self): string
    function checkGuildCapacity(self): string
    function checkPartyQuest(self, event: string): (string, string?)
    function claimAlbaReward(self): "claimed" | "none" | "full"
    function claimShiningStarReward(self, petItemId: number): number
    function claimStarPlanetEventPrize(self, kind: number): number
    function claimStarPlanetGradeReward(self): number
    function claimStarPlanetLuckyTicket(self): (number, number)
    function claimUnpaidStarPoint(self): number
    function claimVoyage(self): string?
    function clearTimedRecords(self, prefix: string): ()
    function completeStarPlanetDailyGoal(self, questId: number): number
    function coreCount(self, itemId: number): number
    function createAlliance(self, name: string): string
    function createFollower(self, skillId: number): boolean
    function createInstance(self, name: string, fieldId: number?, withParty: boolean?): never
    function damageSkin(self): number
    function delay(self, ms: number): boolean
    function directionInput(self, index: number): boolean
    function disbandAlliance(self): string
    function disbandGuild(self): boolean
    function dismountVehicle(self): ()
    function dojangEntriesLeft(self, mode: string): number
    function dojangNextFloor(self): boolean
    function dojangUp(self): boolean
    function donationWorlds(self): { { id: number, name: string } }
    function donorEquipSlots(self, predecessor: number?): {{itemId: number, position: number, sn: string, cost: number}}
    function donorSkillMemory(self, key: string, prepare: boolean?): string
    function drawStarPlanetLuckyTicket(self): (number, number, boolean)
    function dropCashItem(self, itemId: number, position: number, sn: string, count: number): never
    function enterDojang(self, mode: string): string?
    function enterMerchantUnionDock(self): string?
    function enterSharedRoom(self, name: string): never
    function enterStarPlanet(self): string
    function evolvePet(self, sn: string): boolean
    function exchange(self, items: { [number]: number }, meso: number?, periodDays: number?, points: { maplePoint: number?, votePoint: number?, donationPoint: number?, nxCredit: number? }?, periodMinutes: number?): boolean
    function exchangeAt(self, tab: number, position: number, sn: string, items: { [number]: number }, keep: boolean?): boolean
    function expToLevel(self, level: number): number
    function fadeInOut(self, fadeInMs: number, holdMs: number, fadeOutMs: number, alpha: number): ()
    function familiarCount(self): number
    function fieldSound(self, path: string): ()
    function forceFlip(self, facing: string): boolean
    function forcedInput(self, input: string): boolean
    function forcedLook(self, items: {number}): boolean
    function forcedMove(self, direction: string, distance: number): boolean
    function forgetProfession(self, skill: number): string?
    function freeSlots(self, inventoryType: number): number
    function funcKeyFree(self, key: number): boolean
    function gainAp(self, amount: number): boolean
    function gainCore(self, itemId: number, count: number?): boolean
    function gainDex(self, amount: number): boolean
    function gainExp(self, amount: number, showMessage: boolean?): boolean
    function gainFame(self, amount: number, showMessage: boolean?): boolean
    function gainHp(self, amount: number): ()
    function gainInt(self, amount: number): boolean
    function gainItem(self, itemId: number, count: number?): boolean
    function gainLuk(self, amount: number): boolean
    function gainMaxHp(self, amount: number): boolean
    function gainMaxMp(self, amount: number): boolean
    function gainMoney(self, amount: number, showMessage: boolean?): boolean
    function gainMp(self, amount: number): ()
    function gainPetTameness(self, slot: number, amount: number): boolean
    function gainRandomEquip(self, kind: string, levelSpan: number?): boolean
    function gainSp(self, amount: number, showMessage: boolean?): boolean
    function gainStr(self, amount: number): boolean
    function gainWp(self, amount: number): boolean
    function giveItemBuff(self, itemId: number, stat: string, value: number, seconds: number): boolean
    function giveRewardBox(self, itemId: number, count: number, claimDays: number?): boolean
    function hasCircuitCore(self, itemId: number): boolean
    function hasDonorService(self, key: string, scope: string): boolean
    function hasFamiliar(self, familiarId: number): boolean
    function hasItem(self, itemId: number, count: number?): boolean
    function hasStarPlanetEventPrize(self, kind: number): boolean
    function hireTutor(self, on: boolean): ()
    function incInventorySlots(self, inventoryType: number, count: number): boolean
    function increaseAllianceCapacity(self): string
    function increaseGuildCapacity(self): string
    function isStarPlanetShiningStar(self): boolean
    function isWearing(self, itemId: number): boolean
    function isZeroBeta(self): boolean
    function itemCount(self, itemId: number): number
    function learnProfession(self, skill: number): string?
    function leaveDojang(self): ()
    function leaveInstance(self): never
    function leaveStarPlanet(self): never
    function levelUpProfession(self, skill: number): string?
    function listEmptyStoneShields(self): {{position: number, itemId: number, sn: string, mainGrade: number, bonusGrade: number, summary: string}}
    function listTransferableSecondaries(self, requirePotential: boolean): {{position: number, itemId: number, sn: string, mainGrade: number, bonusGrade: number, summary: string}}
    function listTransferableStoneShields(self): {{position: number, itemId: number, sn: string, mainGrade: number, bonusGrade: number, summary: string}}
    function merchantUnionStartsLeft(self): number
    function message(self, text: string, kind: ("system" | "notice" | "gameDesc")?): ()
    function mirrorDungeonStage(self, offset: number): number
    function mirrorStudy(self, skill: number, tier: number): boolean
    function monologue(self, text: string, last: boolean?): ()
    function monsterCardCount(self): number
    function monsterParkBuyTicket(self, tier: string): string
    function monsterParkCourses(self, tier: string?): { { event: string, name: string, levelMin: number, levelMax: number } }
    function monsterParkEntries(self): (number, number)
    function monsterParkExchangeExtreme(self): string
    function monsterParkExchangeTicket(self, tier: string): string
    function monsterParkExtremeProgress(self): { kills: number, goal: number, summoned: boolean }?
    function monsterParkExtremes(self): { { event: string, name: string } }
    function monsterParkSummonBoss(self): string
    function monsterParkTicketBuysLeft(self): number
    function monsterParkTier(self, name: string?): { name: string, levelMin: number, levelMax: number, ticket: number, piece: number, price: number }?
    function moveParticle(self, type: string, startX: number, startY: number, endX: number, endY: number, moveMs: number, total: number, sprayMin: number, sprayMax: number): ()
    function nextZeroWeaponLevel(self): number
    function oneTimeAction(self, action: number, repeatMs: number?): boolean
    function openBoxItem(self, boxItemId: number): boolean
    function openCommerce(self): string?
    function openGuildCreate(self): ()
    function openGuildMark(self): ()
    function openMirrorDungeonList(self): ()
    function openNpc(self, templateId: number): never
    function openStarPlanetMatching(self, gameId: number): boolean
    function openTrendShop(self): boolean
    function openUI(self, uiType: number): boolean
    function openUIWithOption(self, uiType: number, option: number): boolean
    function openVessel(self): string?
    function outOfLivesIn(self, fieldId: number): boolean
    function partyMemberBelowLevel(self, minLevel: number): string?
    function partyMemberLacking(self, itemId: number): string?
    function partyMembers(self, sameField: boolean?): { number }
    function partyQuestCount(self, event: string): number
    function partyQuestLimit(self, event: string): number
    function patternInput(self, pattern: string, act: number, count: number, timeMs: number): boolean
    function pets(self): { { sn: string, itemId: number, name: string, level: number, tameness: number, repleteness: number, dead: boolean, active: boolean, canEvolve: boolean } }
    function playVideo(self, path: string, muteSound: boolean?): boolean
    function postScreenMessage(self, text: string): number
    function professionLevel(self, skill: number): number
    function professionMaxProficiency(self, skill: number): number
    function professionProficiency(self, skill: number): number
    function progressMessage(self, text: string): ()
    function quest(self, questId: number): Quest
    function questEx(self, questId: number, key: string): string
    function questState(self, questId: number): number
    function quoteInverseCodex(self): {level: number, maxLevel: number, cost: number}?
    function quoteSecondaryToStoneShield(self, position: number, sn: string, shieldPosition: number?, shieldSn: string?): ({secondaryId: number, secondarySn: string, mainGrade: number, mainLines: {{text: string, grade: number}}, bonusGrade: number, bonusLines: {{text: string, grade: number}}, price: number, usingExistingShield: boolean}?, string)
    function quoteStoneShieldToSecondary(self, shieldPosition: number, shieldSn: string, secondaryPosition: number, secondarySn: string): ({shieldPosition: number, shieldSn: string, shieldMainGrade: number, shieldMainLines: {{text: string, grade: number}}, shieldBonusGrade: number, shieldBonusLines: {{text: string, grade: number}}, secondaryId: number, secondarySn: string, secondaryHasPotential: boolean, price: number}?, string)
    function redeemStarPlanetExpGauge(self): (number, number)
    function redrawStarPlanetLuckyTicket(self): (number, number)
    function refreshDonorBenefits(self): ()
    function releaseCamera(self): boolean
    function removeFollowers(self): ()
    function removeItem(self, itemId: number, count: number?): boolean
    function removeSkill(self, skill: number): boolean
    function rename(self, name: string, donationCost: number): never
    function resetAp(self, stat: string): boolean
    function resetBossEntry(self, group: string): boolean
    function resetForcedStat(self): ()
    function resetFuncKey(self, skill: number): ()
    function resetStory(self, key: string): boolean
    function retreatVoyage(self): boolean
    function returnToStarArena(self): never
    function revivePet(self, sn: string, lifeItemId: number): boolean
    function rideVehicle(self, skillId: number): boolean
    function rollItemReward(self, tableItemId: number, spentItemId: number?): (number?, number?)
    function rollNebuliteBox(self): number
    function screenAutoLetterBox(self, path: string, z: number?): ()
    function screenEffect(self, path: string): ()
    function scrollMonologue(self, text: string, align: number, speed: number, decTic: number, stayModal: boolean?): ()
    function sellItemRange(self, tab: number, startPosition: number, endPosition: number, expected: {{position: number, sn: string, count: number}}): ({count: number, meso: number}?, string)
    function sellableItems(self, tab: number): {{position: number, itemId: number, sn: string, count: number, price: number}}
    function sendStarPlanetResult(self): boolean
    function serviceItems(self, tab: number): {{position: number, itemId: number, sn: string, count: number}}
    function setAllianceNotice(self, notice: string): string
    function setAndroidLook(self, id: number): boolean
    function setBitsCase(self, itemId: number): boolean
    function setDamageSkin(self, skin: number): "changed" | "unchanged" | "invalid" | "zero" | "basiceff"
    function setDirectionMode(self, set: boolean, delay: number?): ()
    function setDressUpInfo(self, look: { face: number?, hair: number?, clothe: number?, skin: number?, mixBase: number?, mixAdd: number?, mixProb: number? }): boolean
    function setEmotion(self, emotion: number, durationMs: number): ()
    function setFace(self, face: number): boolean
    function setFaceOff(self, itemId: number): boolean
    function setForcedStat(self, stats: { str: number?, dex: number?, int: number?, luk: number?, pad: number?, pdd: number?, mad: number?, mdd: number?, acc: number?, eva: number?, speed: number?, jump: number?, speedMax: number? }): ()
    function setFuncKeySkill(self, skill: number, key: number): ()
    function setHair(self, hair: number): boolean
    function setInGameDirectionMode(self, set: boolean?, options: { blackFrame: boolean?, frameArg: number? }?): ()
    function setJob(self, job: number): boolean
    function setLevel(self, level: number): boolean
    function setMazeArea(self, area: string, x: number, y: number): boolean
    function setNewEquipPotential(self, itemId: number, grade: number): boolean
    function setSessionValue(self, key: string, value: string): boolean
    function setSkin(self, skin: number): boolean
    function setStandAlone(self, on: boolean): ()
    function setTimedRecord(self, key: string, period: "day" | "week" | "lifetime", value: number): boolean
    function setVanish(self, on: boolean): boolean
    function setZeroSubLook(self, skin: number, hair: number, face: number): boolean
    function shooterAddBattery(self, kind: number, charges: number?): boolean
    function shooterAddHeart(self): boolean
    function shooterBegin(self, options: { hearts: number?, maxHearts: number? }?): boolean
    function shooterClear(self): boolean
    function shooterEnd(self): ()
    function shooterFail(self): boolean
    function shooterLevelUp(self): boolean
    function shooterReady(self, stage: number, boss: boolean): boolean
    function shooterState(self): { hearts: number, level: number, stage: number }?
    function showAdditionalEffect(self): boolean
    function showAvatarOriented(self, path: string): ()
    function showClock(self, seconds: number): ()
    function showDirectionEffect(self, path: string, durationMs: number, x: number, y: number, options: { z: number?, npc: number?, screenLayer: boolean?, faceLayer: boolean? }?): boolean
    function showDojangRanking(self): boolean
    function showGuildRanking(self): boolean
    function showNpc(self, templateId: number, view: boolean, nameTag: boolean?): boolean
    function showReservedEffect(self, scene: string, screenCoord: boolean?): boolean
    function signalInstance(self, name: string, a: any?, b: any?, c: any?, d: any?): boolean
    function skillLevel(self, skillId: number): number
    function spawnMirrorDungeonBoss(self): boolean
    function speaker(self, templateId: number): Npc
    function squadCreate(self, event: string): string?
    function squadInfo(self, event: string): {state: string, leader: string?, members: {string}, capacity: number, secondsLeft: number, isLeader: boolean, isMember: boolean, channel: number, onChannel: boolean}
    function squadJoin(self, event: string): string?
    function squadLeave(self, event: string): boolean
    function squadRemove(self, event: string, name: string): boolean
    function squadStart(self, event: string): string
    function stageClear(self, exp: number): ()
    function starPlanet(self): {starPoint: number, grade: number, isShiningStar: boolean, roundStarPoint: number, retentionRemaining: number, dailyStarPoint: number, expGauge: number, games: {{gameId: number, point: number, playCount: number, winCount: number}}}
    function starPlanetCafeMenu(self): { { itemId: number, price: number } }
    function starPlanetExpGauge(self): number
    function startMerchantUnionVoyage(self): string?
    function staticScreenMessage(self, text: string): ()
    function storyResetLeft(self, key: string): number
    function takeStarPlanetPhoto(self, npcId: number): (number, number)
    function teachSkill(self, skill: number, level: number, masterLevel: number?): boolean
    function teachSkillFor(self, skill: number, level: number, days: number): boolean
    function teleport(self, portal: string): boolean
    function tellStarPlanetFortune(self): (number, number, boolean)
    function themeParkCarried(self, cubeId: number): number
    function themeParkCube(self, position: number, sn: string, cubeId: number, carried: boolean, maplePoints: number): ({grade: number, lines: {{text: string, stat: string, value: number, grade: number}}}?, string)
    function themeParkCubeFee(self, position: number, sn: string, cubeId: number): number?
    function themeParkEquips(self): {{position: number, itemId: number, sn: string, bonus: boolean}}
    function themeParkLines(self, position: number, sn: string, bonus: boolean?): {{text: string, stat: string, value: number, grade: number}}
    function themeParkStats(self, position: number, sn: string, cubeId: number): {string}
    function timedRecord(self, key: string, period: "day" | "week" | "lifetime"): number
    function transferDonationPoints(self, worldId: number, amount: number): boolean
    function transferSecondaryToStoneShield(self, position: number, sn: string, shieldPosition: number?, shieldSn: string?): (number?, string)
    function transferStoneShieldToSecondary(self, shieldPosition: number, shieldSn: string, secondaryPosition: number, secondarySn: string): (boolean, string)
    function tremble(self, heavy: boolean, delayMs: number, force: number): ()
    function tutorHint(self, index: number, durationMs: number): ()
    function tutorSay(self, text: string, width: number, durationMs: number): ()
    function unlockInnerAbility(self): boolean
    function upgradeInverseCodex(self, level: number, cost: number): (boolean, string)
    function upgradeZeroWeapon(self, keepUpgrades: boolean): boolean
    function useEncounterPortal(self, portalId: number): never
    function useStarPlanetMountCoupon(self, itemId: number): number
    function useVegaService(self, action: string, position: number, sn: string, itemId: number, cash: number, materialPosition: number?, materialSn: string?, materialId: number?, fever: boolean?, stars: number?, meso: number?): string
    function validLooks(self, ids: {number}): {number}
    function vegaEnhanceQuote(self, position: number, sn: string, scrollId: number, fever: boolean): {stars: number, meso: number, cash: number, success: number, destroy: number, fever: boolean, gains: {number}}?
    function vegaEquipOption(self, action: string, position: number, sn: string, materialId: number): number
    function vegaScroll(self, action: string, itemId: number): boolean
    function warp(self, fieldId: number, portal: (number | string)?): never
    function wearNewEquip(self, itemId: number): boolean
    function weatherNotice(self, text: string, type: number, ms: number): ()
    function wornItemFor(self, itemId: number): number
    function wp(self): number
    function zeroInfo(self): { beta: boolean, subHp: number, subMp: number, subMaxHp: number, subMaxMp: number }
    function zeroWeaponTier(self): number
end

declare function bossEntryBlockedText(group: string, name: string): string
declare function bossEntryName(group: string): string
declare function bossEntryResetText(group: string): string
declare function bossGradeMinLevel(group: string, difficulty: number): number
declare function bossGradeReqItem(group: string, difficulty: number): number
declare function fieldLevelLimit(fieldId: number): number?
declare function fieldName(fieldId: number): string
declare function itemBuffMinutes(itemId: number): number
declare function itemSlotMax(itemId: number): number
declare function jobCategory(job: number): number
declare function log(message: string): ()
declare function mobDropItemPeriod(templateId: number): number
declare function monsterParkCourse(slug: string): { field: number, name: string, tier: string, levelMin: number, levelMax: number }?
declare function monsterParkExtreme(slug: string): { field: number, name: string, bossLastForm: number }?
declare function noviceSkillAsRace(skillId: number, job: number): number
declare function partyQuestByButton(buttonCode: number): { questId: number, levelMin: number, levelMax: number }?
declare function theSeedFloorExp(floor: number): number
declare function theSeedFloorPoints(floor: number): number
declare function theSeedPillMs(itemId: number): number
