#ifndef LONEMS_NET_OPCODES_H_
#define LONEMS_NET_OPCODES_H_

#include <cstdint>
#include <string_view>

namespace lonems::net {

inline constexpr int32_t kUnknownOpcode = -999;

namespace opcode {

enum class Client : int32_t {
  // Not found in the v162.4 IDB yet.
  kUseAuthServer = kUnknownOpcode,
  // Not found in the v162.4 IDB yet.
  kExceptionLog = kUnknownOpcode,
  // sub_13111A0; meaning unknown.
  kUnknown3 = 3,
  // sub_13127E0; meaning unknown.
  kUnknown7 = 7,
  // CLogin_OnStepChanged 0x9D7D00 after a new CUIWorldSelect; wants worlds.
  kWorldSelectInfoRequest = 26,
  // CLogin_SendCheckUserLimitPacket 0x9D15B0, COutPacket at 0x9D15FB.
  kCheckUserLimit = 30,
  // CLogin_SendConfirmEULAPacket 0x9D1C00; named after its sender.
  kLoginSendConfirmEULACancelPacket = 31,
  // CLogin_SendSetGenderPacket 0x9D1D10.
  kSetGender = 32,
  // CLogin::OnCheckPasswordResult 0x9DD2B0, CLogin_OnCheckPinCodeResult.
  kCheckPinCode = 33,
  // CLogin_OnCheckPinCodeResult 0x9DB3B0, case 1 (register a PIN).
  kUpdatePinCode = 34,
  // CLogin_OnCheckPinCodeResult 0x9DB3B0, case 0 (PIN accepted).
  kWorldRequest = 35,
  // CLogin_GotoWorldSelect 0x9DB2D0, leaving char select; KMST CP_LogoutWorld.
  kLogoutWorld = 36,
  // sub_5C8360; meaning unknown.
  kUnknown37 = 37,
  // sub_5C8530; meaning unknown.
  kUnknown39 = 39,
  // CClientSocket_OnConnect 0x6106C0, migrate branch at 0x611107.
  kMigrateIn = 40,
  // CLogin_SendCheckDuplicatedIDPacket 0x9D4000, COutPacket at 0x9D409D.
  kCheckDuplicatedID = 41,
  // sub_E45FD0; meaning unknown.
  kUnknown44 = 44,
  // CLogin_SendDeleteCharPacket 0x9D3970, COutPacket at 0x9D3B7B.
  kDeleteCharacter = 45,
  // 0x9D42E0; KMST CP_ReservedDeleteCharacterConfirm.
  kReservedDeleteCharacterConfirm = 46,
  // 0x9D1B50; KMST CP_ReservedDeleteCharacterCancel.
  kReservedDeleteCharacterCancel = 47,
  // CClientSocket_OnConnect 0x6106C0; meaning unknown.
  kUnknownWvsApp49 = 49,
  // CSecurityClient method 0x1738190 (descriptive name), called by OnConnect.
  kSecurityClientLocale = 50,
  // Virtualized; live log value. KMST CWvsApp::Run sends 0x86 (v176 134).
  kPrivateServerPacket = 51,
  // CLogin_SendSelectCharPacket 0x9DA9B0, LoginOpt 0: new PIC + character.
  kSelectCharacterWithRegisterSPW = 52,
  // CLogin_Init 0x9D8E90, empty, at its end; meaning unknown, needs no reply.
  kLoginInitRequest = 58,
  // CUIAlba::SendAlbaRequest 0xDBC940; KMST CP_AlbaRequest (same sender).
  kAlbaRequest = 60,
  // sub_E26810; meaning unknown.
  kUnknownUICharacterCard61 = 61,
  // CClientSocket_SendPermissionRequest 0x60E3C0, sent from OnConnect.
  kPermissionRequest = 66,
  // CLogin_SendCheckPasswordPacket 0x9DC1B0, COutPacket at 0x9DC58F.
  kCheckPassword = 67,
  // Live client log after channel select; sender virtualized, not found.
  kSelectWorld = 70,
  // CLogin_SendSelectCharPacket 0x9DA9B0, COutPacket at 0x9DADFB.
  kSelectCharacter = 72,
  // CLogin_Update 0x9E1BC0: PIC + character, gated by CSecurityClient+0x140.
  kSelectCharacterWithSPW = 75,
  // CClientSocket_OnCheckAliveAck 0x612C70 @0x612C9C, reply to Server 34.
  kAliveAck = 76,
  // CWvsApp_SendBackupPacket 0x16543B0, KMST CP_ClientDumpLog.
  kClientDumpLog = 77,
  // CLogin_SendCheckPasswordPacket 0x9DC1B0 @0x9DC385, NMCO LoginAuth failed.
  kNmcoLoginAuthFailed = 79,
  // sub_9D0CA0; meaning unknown.
  kUnknown80 = 80,
  // CLogin_SendNewCharPacket 0x9D51A0, COutPacket at 0x9D5279.
  kCreateNewCharacter = 81,
  // sub_9D5390; meaning unknown.
  kUnknownLogin82 = 82,
  // sub_5DAAB0; KMST CP_UserTransferFieldRequest (same caller).
  kUserTransferFieldRequest = 85,
  // sub_78F580; v176 USER_TRANSFER_CHANNEL_REQUEST (order).
  kUserTransferChannelRequest = 86,
  // sub_78F780; v176 USER_TRANSFER_TO_HUB_REQUEST (order).
  kUserTransferToHubRequest = 87,
  // sub_7C6100; v176 WORLD_TRANSFER_REQUEST (order).
  kWorldTransferRequest = 88,
  // sub_7C6100; v176 WORLD_TRANSFER_SHINNING_STAR_REQUEST (order).
  kWorldTransferShinningStarRequest = 89,
  // sub_778480; KMST CP_UserMigrateToCashShopRequest (same caller).
  kUserMigrateToCashShopRequest = 90,
  // CUIPvPLauncher::OnStart 0x11626F0; v176 USER_MIGRATE_TO_PVP_REQUEST.
  kUserMigrateToPvpRequest = 91,
  // CUIPvPLauncher::OnStart 0x11626F0; v176 PARTY_MIGRATE_TO_PVP_REQUEST.
  kPartyMigrateToPvpRequest = 92,
  // MigrateToTargetFarm 0x14D7E00; KMST CP_UserMigrateToMonsterFarm.
  kUserMigrateToMonsterFarm = 93,
  // sub_1674FC0; KMST CP_UserMigrateToMonsterFarmByInviteItem (order).
  kUserMigrateToMonsterFarmByInviteItem = 94,
  // CUIAswanStart::OnButtonClicked 0xDCEEA0; KMST CP_UserTransferAswanRequest.
  kUserTransferAswanRequest = 95,
  // sub_16ACF90; KMST CP_UserTransferAswanReadyRequest (order).
  kUserTransferAswanReadyRequest = 96,
  // sub_12FFA00; KMST CP_AswanRetireRequest (order).
  kAswanRetireRequest = 97,
  // CUIPvPLauncherHardCore::OnCreate 0x1163A30; KMST CP_UserRequestPvPStatus.
  kUserRequestPvPStatus = 98,
  // sub_7CE050; KMST CP_UserMigrateToPveRequest (same caller).
  kUserMigrateToPveRequest = 99,
  // CUserLocal::HandleXKeyDown 0x14CF480; KMST CP_UserSitRequest (same sender).
  kUserSitRequest = 102,
  // sub_16A4FE0; KMST CP_UserPortableChairSitRequest (encodes).
  kUserPortableChairSitRequest = 103,
  // sub_167A6A0; meaning unknown.
  kUnknown104 = 104,
  // sub_1513D20; KMST CP_UserShootAttack (same caller).
  kUserShootAttack = 105,
  // sub_1549670; meaning unknown.
  kUnknownUserLocal106 = 106,
  // sub_1511F20; meaning unknown.
  kUnknownUserLocal107 = 107,
  // sub_15420C0; meaning unknown.
  kUnknown109 = 109,
  // sub_14C7A10; meaning unknown.
  kUnknownUserLocal110 = 110,
  // SetDamagedByHekatonFieldSkill 0x14D52D0; KMST CP_UserMagicAttack.
  kUserMagicAttack = 111,
  // sub_15396F0; KMST CP_UserBodyAttack (order).
  kUserBodyAttack = 112,
  // sub_7AAD10; KMST CP_UserAreaDotAttack (order).
  kUserAreaDotAttack = 113,
  // sub_1509750; KMST CP_UserMovingShootAttackPrepare (order).
  kUserMovingShootAttackPrepare = 114,
  // CUserLocal::Update 0x1526600; KMST CP_UserHit (same sender).
  kUserHit = 115,
  // CWvsContext::SendAndroidEmotionChange 0x16DAD00; named after its sender.
  kWvsContextSendAndroidEmotionChange = 116,
  // sub_16FFBA0; meaning unknown.
  kUnknown117 = 117,
  // SendActiveMonkeyEffectItemChange 0x17000F0; KMST CP_UserMonkeyEffectItem.
  kUserMonkeyEffectItem = 118,
  // SendActiveNickItemChange 0x16FFFC0; KMST CP_UserActivateNickItem.
  kUserActivateNickItem = 119,
  // sub_16DAE10; KMST CP_UserActivateDamageSkin (same caller).
  kUserActivateDamageSkin = 120,
  // SendDefaultWingItemChange 0x16FFD10; KMST CP_UserDefaultWingItem.
  kUserDefaultWingItem = 121,
  // SendKaiserTransformItemChange 0x16FFDF0; KMST CP_UserKaiserTransformWing.
  kUserKaiserTransformWing = 122,
  // SendKaiserTransformItemChange 0x16FFDF0; KMST CP_UserKaiserTransformTail.
  kUserKaiserTransformTail = 123,
  // sub_1499430; KMST CP_UserUpgradeTombEffect (encodes).
  kUserUpgradeTombEffect = 124,
  // sub_149A480; meaning unknown.
  kUnknown127 = 127,
  // sub_1110CA0; meaning unknown.
  kUnknown129 = 129,
  // sub_16D85F0; meaning unknown.
  kUnknownWvsContext130 = 130,
  // sub_16D1BC0; meaning unknown.
  kUnknownWvsContext131 = 131,
  // sub_1110BC0; meaning unknown.
  kUnknown132 = 132,
  // sub_ED3710; meaning unknown.
  kUnknown133 = 133,
  // CUserLocal::TalkToNpc 0x1504AF0; KMST CP_UserSelectNpc (same sender).
  kUserSelectNpc = 134,
  // sub_16DAEC0; KMST CP_UserRemoteShopOpenRequest (order).
  kUserRemoteShopOpenRequest = 135,
  // CScriptMan::OnAskAngelicBuster 0xC43C10; KMST CP_UserScriptMessageAnswer.
  kUserScriptMessageAnswer = 136,
  // CShopDlg::SendRechargeRequest 0xC57C40; KMST CP_UserShopRequest.
  kUserShopRequest = 137,
  // sub_F84F10; meaning unknown.
  kUnknown138 = 138,
  // CTrunkDlg::SendGetItemRequest 0xDA19C0; KMST CP_UserTrunkRequest.
  kUserTrunkRequest = 139,
  // sub_1700560; KMST CP_UserEntrustedShopRequest (order).
  kUserEntrustedShopRequest = 140,
  // sub_D3B060; KMST CP_UserStoreBankRequest (order).
  kUserStoreBankRequest = 141,
  // CTabReceive::ReceiveParcel 0xBA5520; KMST CP_UserParcelRequest.
  kUserParcelRequest = 142,
  // CUserLocal::DoActiveSkill_RepeatSkill 0x1547CB0; KMST CP_UserEffectLocal.
  kUserEffectLocal = 143,
  // sub_1536E40; KMST CP_UserSpecialEffectLocal (order).
  kUserSpecialEffectLocal = 144,
  // CUserLocal::TryDoingMagicAttack 0x14FAE10; KMST CP_UserFinalAttackRequest.
  kUserFinalAttackRequest = 145,
  // TryDoingMagicAttack 0x14FAE10; KMST CP_UserCreateAreaDotRequest.
  kUserCreateAreaDotRequest = 146,
  // sub_14DA2A0; KMST CP_UserCreateHolidomRequest (order).
  kUserCreateHolidomRequest = 147,
  // sub_1676500; KMST CP_ReqMakingSkillEff (order).
  kReqMakingSkillEff = 148,
  // CUIShopOptionScanner::OnCreate 0x11FCD80; KMST CP_ShopScannerRequest.
  kShopScannerRequest = 149,
  // CUIShopOptionScanResult_OnButtonClicked 0x11F8130; KMST CP_ShopLinkRequest.
  kShopLinkRequest = 150,
  // CAuction::RegisterItem 0x540C10; KMST CP_AuctionRequest (same sender).
  kAuctionRequest = 151,
  // CAdminShopDlg::SendTradeRequest 0x4B1F30; KMST CP_AdminShopRequest.
  kAdminShopRequest = 152,
  // sub_1678430; KMST CP_UserGatherItemRequest (order).
  kUserGatherItemRequest = 153,
  // sub_1678500; KMST CP_UserSortItemRequest (order).
  kUserSortItemRequest = 154,
  // sub_16A3360; KMST CP_UserChangeSlotPositionRequest (order).
  kUserChangeSlotPositionRequest = 155,
  // sub_1685320; KMST CP_UserTextEquipInfo (order).
  kUserTextEquipInfo = 156,
  // sub_16785D0; KMST CP_UserPopOrPushBagItemToInven (order).
  kUserPopOrPushBagItemToInven = 157,
  // sub_16786D0; KMST CP_UserBagToBagItem (order).
  kUserBagToBagItem = 158,
  // sub_16787B0; KMST CP_UserPourInBagToBag (order).
  kUserPourInBagToBag = 159,
  // sub_16ADC50; KMST CP_UserStatChangeItemUseRequest (order).
  kUserStatChangeItemUseRequest = 160,
  // sub_16A38E0; KMST CP_UserStatChangeItemCancelRequest (order).
  kUserStatChangeItemCancelRequest = 161,
  // sub_16845E0; KMST CP_UserStatChangeByPortableChairRequest (order).
  kUserStatChangeByPortableChairRequest = 162,
  // sub_16AE9E0; KMST CP_UserMobSummonItemUseRequest (order).
  kUserMobSummonItemUseRequest = 163,
  // SendPetFoodItemUseRequest 0x1679480; KMST CP_UserPetFoodItemUseRequest.
  kUserPetFoodItemUseRequest = 164,
  // sub_1679800; KMST CP_UserTamingMobFoodItemUseRequest (order).
  kUserTamingMobFoodItemUseRequest = 165,
  // SendScriptRunItemRequest 0x16AEBD0; KMST CP_UserScriptItemUseRequest.
  kUserScriptItemUseRequest = 166,
  // sub_16AE900; KMST CP_UserRecipeOpenItemUseRequest (encodes).
  kUserRecipeOpenItemUseRequest = 167,
  // sub_DC8620; meaning unknown.
  kUnknown168 = 168,
  // sub_DC3D70; meaning unknown.
  kUnknown169 = 169,
  // sub_DC22D0; meaning unknown.
  kUnknown170 = 170,
  // sub_DC2BF0; meaning unknown.
  kUnknown171 = 171,
  // SendItemUsePacket 0xDB32B0; KMST CP_UserConsumeCashItemUseRequest.
  kUserConsumeCashItemUseRequest = 172,
  // SendItemUsePacket 0xDB33B0; KMST CP_UserAdditionalSlotExtendItemUseRequest.
  kUserAdditionalSlotExtendItemUseRequest = 173,
  // 0x1675820; KMST CP_UserCashPetPickUpOnOffRequest.
  kUserCashPetPickUpOnOffRequest = 174,
  // sub_167AC00; KMST CP_UserCashPetSkillSettingRequest (order).
  kUserCashPetSkillSettingRequest = 175,
  // 0x113ED90; KMST CP_UserOptionChangeRequest.
  kUserOptionChangeRequest = 176,
  // sub_16DA8B0; KMST CP_UserDestroyPetItemRequest (order).
  kUserDestroyPetItemRequest = 177,
  // SendBridleItemUseRequest 0x16A3E10; KMST CP_UserBridleItemUseRequest.
  kUserBridleItemUseRequest = 178,
  // sub_16A46B0; KMST CP_UserSkillLearnItemUseRequest (order).
  kUserSkillLearnItemUseRequest = 179,
  // 0x1685640; KMST CP_UserSkillResetItemUseRequest.
  kUserSkillResetItemUseRequest = 180,
  // sub_16859B0; KMST CP_UserAbilityResetItemUseRequest (order).
  kUserAbilityResetItemUseRequest = 181,
  // sub_16A4850; KMST CP_UserAbilityChangeItemUseRequest (order).
  kUserAbilityChangeItemUseRequest = 182,
  // sub_1686110; KMST CP_UserExpConsumeItemUseRequest (order).
  kUserExpConsumeItemUseRequest = 183,
  // 0x1685D40; KMST CP_UserMonsterLifeInviteItemUseRequest.
  kUserMonsterLifeInviteItemUseRequest = 184,
  // sub_16AD1B0; meaning unknown.
  kUnknown185 = 185,
  // sub_16A04B0; meaning unknown.
  kUnknown186 = 186,
  // sub_1734B20; meaning unknown.
  kUnknown187 = 187,
  // sub_1735500; meaning unknown.
  kUnknown188 = 188,
  // sub_16771A0; meaning unknown.
  kUnknown189 = 189,
  // sub_166FD90; meaning unknown.
  kUnknown190 = 190,
  // sub_1677240; meaning unknown.
  kUnknown192 = 192,
  // sub_16864D0; KMST CP_UserExpItemGetRequest (encodes).
  kUserExpItemGetRequest = 193,
  // sub_1686AB0; KMST CP_UserCharSlotIncItemUseRequest (order).
  kUserCharSlotIncItemUseRequest = 194,
  // sub_1673D10; KMST CP_UserCharRenameItemUseRequest (order).
  kUserCharRenameItemUseRequest = 195,
  // sub_16799D0; KMST CP_UserKaiserColorChangeItemUseRequest (order).
  kUserKaiserColorChangeItemUseRequest = 196,
  // sub_16AEEF0; KMST CP_UserShopScannerItemUseRequest (order).
  kUserShopScannerItemUseRequest = 197,
  // sub_1679F10; KMST CP_UserMapTransferItemUseRequest (encodes).
  kUserMapTransferItemUseRequest = 198,
  // SendPortalScrollUseRequest 0x16DE630; KMST CP_UserPortalScrollUseRequest.
  kUserPortalScrollUseRequest = 199,
  // sub_16DE350; KMST CP_UserFieldTransferRequest (order).
  kUserFieldTransferRequest = 200,
  // sub_1679270; KMST CP_UserUpgradeItemUseRequest (order).
  kUserUpgradeItemUseRequest = 201,
  // sub_1679380; KMST CP_UserUpgradeAssistItemUseRequest (order).
  kUserUpgradeAssistItemUseRequest = 202,
  // sub_1678FA0; KMST CP_UserHyperUpgradeItemUseRequest (order).
  kUserHyperUpgradeItemUseRequest = 203,
  // sub_16790B0; KMST CP_UserExItemUpgradeItemUseRequest (order).
  kUserExItemUpgradeItemUseRequest = 204,
  // sub_16791B0; KMST CP_UserKarmaConsumeItemUseRequest (order).
  kUserKarmaConsumeItemUseRequest = 205,
  // sub_1678EA0; KMST CP_UserEventUpgradeItemUseRequest (order).
  kUserEventUpgradeItemUseRequest = 206,
  // sub_1678AF0; KMST CP_UserItemOptionUpgradeItemUseRequest (order).
  kUserItemOptionUpgradeItemUseRequest = 207,
  // sub_167AF70; KMST CP_UserAdditionalOptUpgradeItemUseRequest (order).
  kUserAdditionalOptUpgradeItemUseRequest = 208,
  // sub_716E30; KMST CP_UserItemSlotExtendItemUseRequest (order).
  kUserItemSlotExtendItemUseRequest = 209,
  // sub_1678BF0; KMST CP_UserWeaponTempItemOptionRequest (order).
  kUserWeaponTempItemOptionRequest = 210,
  // sub_1678CA0; KMST CP_UserItemSkillSocketUpgradeItemUseRequest (order).
  kUserItemSkillSocketUpgradeItemUseRequest = 211,
  // sub_1678DA0; KMST CP_UserItemSkillOptionUpgradeItemUseRequest (order).
  kUserItemSkillOptionUpgradeItemUseRequest = 212,
  // sub_716E30; KMST CP_UserFreeMiracleCubeItemUseRequest (order).
  kUserFreeMiracleCubeItemUseRequest = 213,
  // Update 0x71A300; KMST CP_UserEquipmentEnchantWithSingleUIRequest.
  kUserEquipmentEnchantWithSingleUIRequest = 214,
  // sub_1679900; KMST CP_UserUIOpenItemUseRequest (order).
  kUserUIOpenItemUseRequest = 215,
  // CWvsContext::SendBagItemRequest 0x16A3A80; KMST CP_UserBagItemUseRequest.
  kUserBagItemUseRequest = 216,
  // sub_1678890; KMST CP_UserItemReleaseRequest (order).
  kUserItemReleaseRequest = 217,
  // OnMemorialCubeResult 0x16A9E50; KMST CP_UserMemorialCubeOptionRequest.
  kUserMemorialCubeOptionRequest = 218,
  // sub_16EBDC0; KMST CP_UserUseNaviFlyingSkillRequest (same caller).
  kUserUseNaviFlyingSkillRequest = 219,
  // PutItem 0x126E490; KMST CP_UserChangeSoulCollectionRequest.
  kUserChangeSoulCollectionRequest = 220,
  // 0x126D340; KMST CP_UserSelectSoulSkillUpRequest.
  kUserSelectSoulSkillUpRequest = 221,
  // sub_16DA1F0; KMST CP_UserAbilityUpRequest (order).
  kUserAbilityUpRequest = 222,
  // sub_16DA3F0; KMST CP_UserAbilityMassUpRequest (order).
  kUserAbilityMassUpRequest = 223,
  // sub_16D9BC0; KMST CP_UserDotHeal (order).
  kUserDotHeal = 224,
  // sub_16D9AF0; KMST CP_UserChangeStatRequest (order).
  kUserChangeStatRequest = 225,
  // sub_16D9A30; KMST CP_UserChangeStatRequestByItemOption (order).
  kUserChangeStatRequestByItemOption = 226,
  // 0x16E9AD0; KMST CP_SetSonOfLinkedSkillRequest.
  kSetSonOfLinkedSkillRequest = 227,
  // sub_16DA630; KMST CP_UserSkillUpRequest (order).
  kUserSkillUpRequest = 228,
  // CUserLocal::TryDoingMagicAttack 0x14FAE10; KMST CP_UserSkillUseRequest.
  kUserSkillUseRequest = 229,
  // sub_1536B00; KMST CP_UserSkillCancelRequest (same caller).
  kUserSkillCancelRequest = 230,
  // sub_153C6E0; KMST CP_UserSkillPrepareRequest (encodes).
  kUserSkillPrepareRequest = 231,
  // sub_16F6D40; KMST CP_UserDropMoneyRequest (same caller).
  kUserDropMoneyRequest = 232,
  // sub_16F6F00; meaning unknown.
  kUnknownUIUserInfo233 = 233,
  // SendCharacterInfoRequest 0x17067B0; KMST CP_UserCharacterInfoRequest.
  kUserCharacterInfoRequest = 235,
  // sub_16DA8B0; meaning unknown.
  kUnknownCtrlPetSlot236 = 236,
  // sub_16D8520; meaning unknown.
  kUnknown237 = 237,
  // sub_1676E90; meaning unknown.
  kUnknown238 = 238,
  // sub_168F6C0; meaning unknown.
  kUnknown239 = 239,
  // sub_16AC610; meaning unknown.
  kUnknown240 = 240,
  // sub_168FBA0; meaning unknown.
  kUnknown241 = 241,
  // 0x16F70A0; KMST CP_UserRegisterPetAutoBuffRequest.
  kUserRegisterPetAutoBuffRequest = 242,
  // sub_16D3E70; KMST CP_UserTemporaryStatUpdateRequest (order).
  kUserTemporaryStatUpdateRequest = 243,
  // sub_14D9D40; KMST CP_UserPortalScriptRequest (encodes).
  kUserPortalScriptRequest = 244,
  // sub_14D0C40; KMST CP_UserPortalTeleportRequest (encodes).
  kUserPortalTeleportRequest = 245,
  // sub_1498480; KMST CP_UserCallingTeleportRequest (same caller).
  kUserCallingTeleportRequest = 246,
  // sub_16DB950; KMST CP_UserMapTransferRequest (same caller).
  kUserMapTransferRequest = 247,
  // CUIAntiMacro_OnButtonClicked 0xE76940; meaning unknown.
  kUnknownUIAntiMacro251 = 251,
  // sub_16EAFC0; KMST CP_UserClaimRequest (encodes).
  kUserClaimRequest = 252,
  // sub_BEC230; KMST CP_UserQuestRequest (encodes).
  kUserQuestRequest = 253,
  // sub_109A990; KMST CP_UserMedalReissueRequest (same caller).
  kUserMedalReissueRequest = 254,
  // OnTemporaryStatReset 0x16D3660; KMST CP_UserCalcDamageStatSetRequest.
  kUserCalcDamageStatSetRequest = 255,
  // CBox2DMan::DestroyBody 0x5A5240; KMST CP_UserB2BodyRequest (same sender).
  kUserB2BodyRequest = 256,
  // CUserLocal::ThrowGrenade 0x14CC4E0; KMST CP_UserThrowGrenade (same sender).
  kUserThrowGrenade = 257,
  // CGrenade::OnLimitTime 0x8D9B00; KMST CP_UserDestroyGrenade (same sender).
  kUserDestroyGrenade = 258,
  // sub_8DA3C0; KMST CP_UserCreateAuraByGrenade (order).
  kUserCreateAuraByGrenade = 259,
  // sub_8D99E0; KMST CP_UserSetMoveGrenade (order).
  kUserSetMoveGrenade = 260,
  // sub_A34C40; KMST CP_UserMacroSysDataModified (order).
  kUserMacroSysDataModified = 261,
  // sub_16A5A20; KMST CP_UserSelectNpcItemUseRequest (order).
  kUserSelectNpcItemUseRequest = 262,
  // sub_167A940; KMST CP_UserLotteryItemUseRequest (order).
  kUserLotteryItemUseRequest = 263,
  // sub_167AA40; KMST CP_UserRouletteStartRequest (order).
  kUserRouletteStartRequest = 264,
  // sub_166E590; KMST CP_UserRouletteResultRequest (order).
  kUserRouletteResultRequest = 265,
  // CUIItemMaker::RequestItemMake 0x101CEC0; KMST CP_UserItemMakeRequest.
  kUserItemMakeRequest = 266,
  // sub_7BECF0; meaning unknown.
  kUnknown267 = 267,
  // sub_16772C0; meaning unknown.
  kUnknown268 = 268,
  // sub_16D3240; meaning unknown.
  kUnknown269 = 269,
  // sub_C26A00; meaning unknown.
  kUnknownRepairDurabilityDlg270 = 270,
  // sub_C26A70; meaning unknown.
  kUnknownRepairDurabilityDlg271 = 271,
  // sub_149AFE0; KMST CP_UserClientTimerEndRequest (same caller).
  kUserClientTimerEndRequest = 273,
  // SendClientResolution 0x149E720; KMST CP_UserClientResolutionResult.
  kUserClientResolutionResult = 274,
  // sub_17001F0; KMST CP_UserFollowCharacterRequest (order).
  kUserFollowCharacterRequest = 275,
  // sub_16DAF50; KMST CP_UserFollowCharacterWithdraw (order).
  kUserFollowCharacterWithdraw = 276,
  // sub_1157CA0; KMST CP_UserSelectPQReward (order).
  kUserSelectPQReward = 277,
  // sub_11577D0; KMST CP_UserRequestPQReward (order).
  kUserRequestPQReward = 278,
  // CWvsContext::OnSetPassenserRequest 0x16E16F0; KMST CP_SetPassenserResult.
  kSetPassenserResult = 279,
  // sub_16D8670; meaning unknown.
  kUnknown281 = 281,
  // sub_14A1AB0; meaning unknown.
  kUnknownUserLocal282 = 282,
  // sub_16D1D20; meaning unknown.
  kUnknown283 = 283,
  // sub_171FF70; meaning unknown.
  kUnknown285 = 285,
  // RequestCreateItemPotLifeSlot 0x1721040; KMST CP_UserRequestCreateItemPot.
  kUserRequestCreateItemPot = 286,
  // sub_1720B00; KMST CP_UserRequestRemoveItemPot (order).
  kUserRequestRemoveItemPot = 287,
  // 0x17217D0; KMST CP_UserRequestIncItemPotLifeSatiety.
  kUserRequestIncItemPotLifeSatiety = 288,
  // 0x1720BC0; KMST CP_UserRequestCureItemPotLifeSick.
  kUserRequestCureItemPotLifeSick = 289,
  // 0x1720E80; KMST CP_UserRequestComplateToItemPot.
  kUserRequestComplateToItemPot = 290,
  // CUIPvPRevive::DrawGaugeBar 0x115B670; KMST CP_UserRequestRespawn.
  kUserRequestRespawn = 291,
  // 0x1692D40; KMST CP_UserConsumeHairItemUseRequest.
  kUserConsumeHairItemUseRequest = 292,
  // sub_8AF140; KMST CP_UserForceAtomCollision (order).
  kUserForceAtomCollision = 293,
  // sub_6D5360; KMST CP_UserDebuffObjCollision (order).
  kUserDebuffObjCollision = 294,
  // sub_149C680; KMST CP_UserUpdateLapidification (order).
  kUserUpdateLapidification = 295,
  // 0x16E1BF0; KMST CP_UserRequestCharacterPotentialSkillRandSet.
  kUserRequestCharacterPotentialSkillRandSet = 296,
  // 0x16E2020; KMST CP_UserRequestCharacterPotentialSkillRandSetUI.
  kUserRequestCharacterPotentialSkillRandSetUI = 297,
  // sub_16A2A30; KMST CP_UserProtectBuffOnDieItemRequest (same caller).
  kUserProtectBuffOnDieItemRequest = 300,
  // sub_149C980; KMST CP_UserKeyDownAreaMoving (same caller).
  kUserKeyDownAreaMoving = 301,
  // SendOpenWeddingExRoomRequest 0x16FEE70; KMST CP_UserCheckWeddingExRequest.
  kUserCheckWeddingExRequest = 302,
  // CFallingCatcher::Update 0x737D70; KMST CP_UserCatchDebuffCollision.
  kUserCatchDebuffCollision = 303,
  // OnAffectedAreaCreated 0x4C6990; KMST CP_UserAffectedAreaCreated.
  kUserAffectedAreaCreated = 304,
  // sub_4C02C0; KMST CP_UserAffectedAreaRemoved (same caller).
  kUserAffectedAreaRemoved = 305,
  // sub_AB92C0; meaning unknown.
  kUnknown306 = 306,
  // sub_1586010; meaning unknown.
  kUnknown309 = 309,
  // sub_16D7850; meaning unknown.
  kUnknown310 = 310,
  // CUserZeroSub::TryDoingTagAssist 0x1581500; meaning unknown.
  kUnknownUserZeroSub311 = 311,
  // sub_14AB3C0; meaning unknown.
  kUnknownField_FPSMode312 = 312,
  // sub_E94180; KMST CP_UserLuckyItemUseRequest (encodes).
  kUserLuckyItemUseRequest = 313,
  // sub_14C5050; meaning unknown.
  kUnknownField314 = 314,
  // CField::DoSlashCommandAdmin 0x7BFFC0; KMST CP_BroadcastMsg (same caller).
  kBroadcastMsg = 315,
  // CUIStatusBar::SendGroupMessage 0x12FAF70; KMST CP_GroupMessage (encodes).
  kGroupMessage = 316,
  // CUIStatusBar::SendGroupMessage 0x12FAF70; KMST CP_FieldUniverseMessage.
  kFieldUniverseMessage = 317,
  // sub_7AAEB0; KMST CP_Whisper (encodes).
  kWhisper = 318,
  // sub_12F9F10; meaning unknown.
  kUnknownUIStatusBar319 = 319,
  // CUIMessenger_OnDestroy 0x10AB8F0; KMST CP_Messenger (same caller).
  kMessenger = 320,
  // CBattleRpsGameDlg_OnButtonClicked 0x587AA0; KMST CP_MiniRoom (same sender).
  kMiniRoom = 321,
  // CPartyList::Init 0x12C7D90; KMST CP_PartyRequest (same sender).
  kPartyRequest = 322,
  // CWvsContext::OnPartyResult 0x1726170; KMST CP_PartyResult (order).
  kPartyResult = 323,
  // sub_1723C30; KMST CP_PartyInvitableSet (order).
  kPartyInvitableSet = 324,
  // SendExpInvitePacket 0x7287E0; KMST CP_ExpeditionRequest.
  kExpeditionRequest = 325,
  // CWvsContext::OnPartyResult 0x1726170; KMST CP_PartyAdverRequest (encodes).
  kPartyAdverRequest = 326,
  // CField::InputGuildName 0x79CE80; KMST CP_GuildRequest (same sender).
  kGuildRequest = 327,
  // CWvsContext::OnGuildResult 0x171B250; KMST CP_GuildResult (order).
  kGuildResult = 328,
  // CUIGuild::OnButtonClicked 0xFD1A00; KMST CP_GuildJoinRequest (order).
  kGuildJoinRequest = 329,
  // CUIGuild::OnButtonClicked 0xFD1A00; KMST CP_GuildJoinCancelRequest (order).
  kGuildJoinCancelRequest = 330,
  // sub_FB22A0; KMST CP_GuildJoinAccept (order).
  kGuildJoinAccept = 331,
  // sub_FB22A0; KMST CP_GuildJoinReject (order).
  kGuildJoinReject = 332,
  // CUIGuildContentRank::OnCreate 0xFDEF50; KMST CP_GuildContentRankRequest.
  kGuildContentRankRequest = 333,
  // CWvsContext_UI_Open 0x16AFBC0; KMST CP_TowerRankRequest (order).
  kTowerRankRequest = 334,
  // CField::DoSlashCommandAdmin 0x7BFFC0; KMST CP_Admin (same sender).
  kAdmin = 335,
  // sub_7D1EE0; KMST CP_Log (order).
  kLog = 336,
  // sub_78FD70; KMST CP_FriendRequest (order).
  kFriendRequest = 337,
  // CStage::OnSetField 0xCF6240; KMST CP_StarFriendRequest (same sender).
  kStarFriendRequest = 338,
  // sub_16BCEE0; meaning unknown.
  kUnknown340 = 340,
  // CMemoListDlg::SetRet 0xA64420; meaning unknown.
  kUnknownMemoListDlg341 = 341,
  // sub_7900E0; meaning unknown.
  kUnknown343 = 343,
  // sub_BA1D00; KMST CP_EnterOpenGateRequest (encodes).
  kEnterOpenGateRequest = 344,
  // sub_7BECF0; KMST CP_SlideRequest (order).
  kSlideRequest = 345,
  // sub_8BAAA0; KMST CP_FuncKeyMappedModified (same caller).
  kFuncKeyMappedModified = 346,
  // CRPSGameDlg::Update 0xC31650; KMST CP_RPSGame (same sender).
  kRPSGame = 347,
  // CGoStopRPSGameDlg_Update 0xC2DF90; KMST CP_GSRPSGame (order).
  kGSRPSGame = 348,
  // CStarPlanetGoStopRPSGameDlg_Update 0xC2E820; KMST CP_StarPlanet_GSRPSGame.
  kStarPlanetGSRPSGame = 349,
  // sub_7CA790; KMST CP_GSRPSForceSelect (order).
  kGSRPSForceSelect = 350,
  // CWvsContext::SendEngagementRequest 0x1693CB0; KMST CP_MarriageRequest.
  kMarriageRequest = 351,
  // SendGetItemRequest 0x1627000; KMST CP_WeddingWishListRequest.
  kWeddingWishListRequest = 352,
  // sub_1710AA0; meaning unknown.
  kUnknown354 = 354,
  // CUIMiniMap_OnMouseButton 0x10C9DE0; meaning unknown.
  kUnknownUIMiniMap355 = 355,
  // CGuildContentMemberMenu::OnButtonClicked 0xFCC030; KMST CP_AllianceRequest.
  kAllianceRequest = 356,
  // CWvsContext::OnAllianceResult 0x171E520; KMST CP_AllianceResult (encodes).
  kAllianceResult = 357,
  // sub_1716A70; meaning unknown.
  kUnknownWvsContext358 = 358,
  // sub_17171C0; meaning unknown.
  kUnknown360 = 360,
  // sub_17169A0; KMST CP_FamilyJoinResult (same caller).
  kFamilyJoinResult = 363,
  // CWvsContext::OnFamilySummonRequest 0x1717020; KMST CP_FamilySummonResult.
  kFamilySummonResult = 366,
  // sub_FD7060; meaning unknown.
  kUnknown368 = 368,
  // sub_16AD350; meaning unknown.
  kUnknown369 = 369,
  // sub_16AD590; meaning unknown.
  kUnknown370 = 370,
  // sub_735D30; meaning unknown.
  kUnknown371 = 371,
  // CWvsContext_OnBlessingOfGreatnessResult 0x16E65B0; meaning unknown.
  kUnknownWvsContext372 = 372,
  // sub_735D30; meaning unknown.
  kUnknownWvsContext373 = 373,
  // sub_173D300; meaning unknown.
  kUnknown375 = 375,
  // sub_15A5520; meaning unknown.
  kUnknown376 = 376,
  // sub_6694F0; meaning unknown.
  kUnknown377 = 377,
  // sub_15BC830; meaning unknown.
  kUnknown378 = 378,
  // sub_5C37D0; meaning unknown.
  kUnknown379 = 379,
  // sub_1509CE0; meaning unknown.
  kUnknown380 = 380,
  // sub_149AC30; meaning unknown.
  kUnknown381 = 381,
  // sub_149ADB0; meaning unknown.
  kUnknownUserLocal382 = 382,
  // sub_1491ED0; meaning unknown.
  kUnknown383 = 383,
  // sub_1491F50; KMST CP_RequestSetBlessOfDarkness (same caller).
  kRequestSetBlessOfDarkness = 384,
  // CStage::OnSetField 0xCF6240; KMST CP_RequestSetHpBaseDamage (same caller).
  kRequestSetHpBaseDamage = 385,
  // CMobPool::OnMobCrcKeyChanged 0xAF2A80; KMST CP_MobCrcKeyChangedReply.
  kMobCrcKeyChangedReply = 386,
  // sub_1071BE0; KMST CP_MakingSkillRequest (encodes).
  kMakingSkillRequest = 387,
  // sub_14B21E0; KMST CP_BroadcastEffectToSplit (encodes).
  kBroadcastEffectToSplit = 388,
  // sub_149BEB0; KMST CP_BroadcastOneTimeActionToSplit (same caller).
  kBroadcastOneTimeActionToSplit = 389,
  // sub_149BF40; meaning unknown.
  kUnknown390 = 390,
  // sub_1532BF0; KMST CP_MicroBuffEndTime (same caller).
  kMicroBuffEndTime = 392,
  // sub_16870B0; KMST CP_RequestSessionValue (order).
  kRequestSessionValue = 393,
  // sub_78F940; KMST CP_UserTransferFreeMarketRequest (encodes).
  kUserTransferFreeMarketRequest = 394,
  // OnRequestSetStealSkillSlot 0x1538BA0; KMST CP_UserRequestSetStealSkillSlot.
  kUserRequestSetStealSkillSlot = 395,
  // sub_1532F10; KMST CP_UserRequestStealSkillMemory (order).
  kUserRequestStealSkillMemory = 396,
  // OnRequestTargetStealSkillList 0x15330B0; KMST CP_UserRequestStealSkillList.
  kUserRequestStealSkillList = 397,
  // sub_16D6490; meaning unknown.
  kUnknown399 = 399,
  // sub_E4C430; KMST CP_ResetCrossHunterAlert (same caller).
  kResetCrossHunterAlert = 401,
  // SendChapterCompleteRequest 0xE4DB10; KMST CP_CrossHunterCompleteRequest.
  kCrossHunterCompleteRequest = 402,
  // CUICrossHunter::SendShopRequest 0xE4CA00; KMST CP_CrossHunterShopRequest.
  kCrossHunterShopRequest = 403,
  // sub_169BEA0; KMST CP_UserEquipSlotLevelMinusItemUseRequest (order).
  kUserEquipSlotLevelMinusItemUseRequest = 404,
  // CBoardGameCell::OpenCard 0xE17850; KMST CP_BoardGameRequest (same sender).
  kBoardGameRequest = 405,
  // 0x1533230; KMST CP_UserRequestFlyingSwordStart.
  kUserRequestFlyingSwordStart = 406,
  // sub_E0B210; KMST CP_BingoRequest (order).
  kBingoRequest = 407,
  // sub_E0BB90; KMST CP_BingoCassandraRequest (order).
  kBingoCassandraRequest = 408,
  // CMob::TryResetUserControlKeydownAttack 0xAE99B0; KMST CP_ActionBarRequest.
  kActionBarRequest = 409,
  // sub_1493600; KMST CP_UserRequestSetOffTrinity (order).
  kUserRequestSetOffTrinity = 410,
  // sub_10A8DE0; KMST CP_MesoRangerRequest (same caller).
  kMesoRangerRequest = 411,
  // sub_1493680; KMST CP_UserRequestSetSmashCount (same caller).
  kUserRequestSetSmashCount = 412,
  // sub_16DA6F0; KMST CP_UserHyperSkillUpRequest (order).
  kUserHyperSkillUpRequest = 413,
  // sub_16DA7A0; KMST CP_UserHyperSkillResetRequset (encodes).
  kUserHyperSkillResetRequset = 414,
  // CWvsContext::SetDressChangedState 0x1675CA0; meaning unknown.
  kUnknownWvsContext415 = 415,
  // sub_E9DDC0; meaning unknown.
  kUnknownUIEntry416 = 416,
  // sub_7CE050; meaning unknown.
  kUnknown417 = 417,
  // OnReturnEffectConfirm 0x1694990; KMST CP_UserReturnEffectResponse.
  kUserReturnEffectResponse = 418,
  // sub_7CE050; KMST CP_GetServerTime (order).
  kGetServerTime = 419,
  // sub_7CA790; KMST CP_GetCharacterPosition (order).
  kGetCharacterPosition = 420,
  // sub_149CA90; KMST CP_UserRequestChangeMobZoneState (order).
  kUserRequestChangeMobZoneState = 421,
  // SendCoreSlotChangeRequest 0x6D87E0; KMST CP_EvolvingRequest.
  kEvolvingRequest = 422,
  // CUIItemMixer::SendMixerRequest 0x1020EF0; KMST CP_UserMixerRequest (order).
  kUserMixerRequest = 423,
  // sub_13255C0; KMST CP_SummonEventReward (order).
  kSummonEventReward = 424,
  // CUIMysticField_OnButtonClicked 0x13265D0; KMST CP_MysticFieldMove (order).
  kMysticFieldMove = 425,
  // CUIYutGame::CheckFinish 0x1408700; KMST CP_YutGameRequest (same sender).
  kYutGameRequest = 426,
  // sub_10212B0; KMST CP_UserJewelCraftRequest (encodes).
  kUserJewelCraftRequest = 427,
  // sub_1021420; meaning unknown.
  kUnknown428 = 428,
  // sub_1675D70; KMST CP_ValuePackRequest (same caller).
  kValuePackRequest = 429,
  // sub_1462470; KMST CP_WaitQueueRequest (encodes).
  kWaitQueueRequest = 430,
  // sub_F2CB10; meaning unknown.
  kUnknown432 = 432,
  // sub_1673E40; meaning unknown.
  kUnknown433 = 433,
  // CTabCollectPiece::GetReward 0xF89D80; KMST CP_GetRewardRequest.
  kGetRewardRequest = 434,
  // 0x1084370; KMST CP_MapleStyleBonusRequest.
  kMapleStyleBonusRequest = 435,
  // CUIMapleStyle::OnButtonClicked 0x1085E80; KMST CP_MapleStyleAdviceRequest.
  kMapleStyleAdviceRequest = 436,
  // CUserLocal::ShowAlamQuestList 0x14B6C70; KMST CP_MapleStyleSetScoreRequest.
  kMapleStyleSetScoreRequest = 437,
  // CTabMentoringMain::OnButtonClicked 0x10A40C0; KMST CP_Mentoring.
  kMentoring = 438,
  // CWvsContext_UI_Open 0x16AFBC0; KMST CP_GetLotteryResult (order).
  kGetLotteryResult = 439,
  // CUserLocal::ShowAlamQuestList 0x14B6C70; KMST CP_RootabyssEnterRequest.
  kRootabyssEnterRequest = 440,
  // sub_7CF330; KMST CP_UserSetItemAction (order).
  kUserSetItemAction = 441,
  // CUIBitsInventory::CanPutItemIntoSlot 0x13FC990; KMST CP_UserSetBitsCase.
  kUserSetBitsCase = 442,
  // CUIAntiMacroLoginSvr_OnKey 0xE5A5D0; meaning unknown.
  kUnknownUIAntiMacroLoginSvr444 = 444,
  // sub_11AC690; meaning unknown.
  kUnknown445 = 445,
  // sub_1332A40; KMST CP_TimeGateRequest (same caller).
  kTimeGateRequest = 446,
  // sub_4CDAC0; KMST CP_UserSelectAndroid (order).
  kUserSelectAndroid = 448,
  // CUserLocal::CheckNpcSpeechQuest 0x14ADF40; KMST CP_UserCompleteNpcSpeech.
  kUserCompleteNpcSpeech = 449,
  // sub_149DCC0; KMST CP_UserCompleteAnotherUserCheck (same caller).
  kUserCompleteAnotherUserCheck = 450,
  // sub_16D7A50; meaning unknown.
  kUnknown451 = 451,
  // sub_16D7BA0; meaning unknown.
  kUnknown452 = 452,
  // OnUserDamageOnFallingCheck 0x16D7CF0; KMST CP_UserDamageOnFallingCheck.
  kUserDamageOnFallingCheck = 453,
  // OnPersonalShopBuyCheck 0x16D7E20; KMST CP_UserCompletePersonalShopBuyCheck.
  kUserCompletePersonalShopBuyCheck = 454,
  // sub_16763F0; meaning unknown.
  kUnknown455 = 455,
  // sub_166F470; meaning unknown.
  kUnknown456 = 456,
  // CAddAttackAfterSkill::ResetAddSkill 0x4A6CF0; KMST CP_AddAttackReset.
  kAddAttackReset = 458,
  // sub_EE8120; KMST CP_SetEventNameTag (encodes).
  kSetEventNameTag = 459,
  // sub_4C5E60; KMST CP_UserAffectedAreaRemoveByTime (order).
  kUserAffectedAreaRemoveByTime = 460,
  // CUIJobFreeChange_OnButtonClicked 0x1032E20; KMST CP_RequestFreeChangeJob.
  kRequestFreeChangeJob = 461,
  // sub_E80CF0; KMST CP_LibraryStartScript (same caller).
  kLibraryStartScript = 462,
  // sub_166F930; KMST CP_ChannelUserCountRequest (same caller).
  kChannelUserCountRequest = 463,
  // sub_10408D0; meaning unknown.
  kUnknown464 = 464,
  // sub_EC6350; meaning unknown.
  kUnknown465 = 465,
  // sub_16BC340; meaning unknown.
  kUnknown466 = 466,
  // sub_16BC5E0; meaning unknown.
  kUnknown467 = 467,
  // sub_16BC9A0; meaning unknown.
  kUnknown468 = 468,
  // sub_1676920; meaning unknown.
  kUnknown469 = 469,
  // sub_1673250; meaning unknown.
  kUnknown470 = 470,
  // sub_149F620; meaning unknown.
  kUnknownUserLocal471 = 471,
  // sub_166FA10; meaning unknown.
  kUnknown472 = 472,
  // sub_1676D40; meaning unknown.
  kUnknown473 = 473,
  // CUserLocal::DoActiveSkill_RepeatSkill 0x1547CB0; meaning unknown.
  kUnknownUserLocal474 = 474,
  // CUISoulWaitingLines_OnButtonClicked 0x127E530; KMST CP_SoulDungeonSys.
  kSoulDungeonSys = 475,
  // SendRequest 0xE41520; KMST CP_UserCoordinationContestRequest.
  kUserCoordinationContestRequest = 476,
  // sub_167BA30; KMST CP_UserSoulEffectRequest (same caller).
  kUserSoulEffectRequest = 477,
  // sub_16DCC80; KMST CP_UserSpinOffNewModifyRequest (same caller).
  kUserSpinOffNewModifyRequest = 478,
  // sub_128DDE0; meaning unknown.
  kUnknownUISpinOffChapter479 = 479,
  // sub_168F430; meaning unknown.
  kUnknownTabBlackList480 = 480,
  // sub_166F8C0; meaning unknown.
  kUnknown481 = 481,
  // sub_E102F0; meaning unknown.
  kUnknownUIBlockbuster482 = 482,
  // sub_130D500; meaning unknown.
  kUnknown483 = 483,
  // sub_1609B40; meaning unknown.
  kUnknown485 = 485,
  // sub_BC73A0; KMST CP_PetAction (encodes).
  kPetAction = 486,
  // CPet::ParseCommand 0xBC4050; KMST CP_PetInteractionRequest (same sender).
  kPetInteractionRequest = 487,
  // CPet::SendDropPickUpRequest 0xBC2330; KMST CP_PetDropPickUpRequest.
  kPetDropPickUpRequest = 488,
  // sub_16AE740; KMST CP_PetStatChangeItemUseRequest (order).
  kPetStatChangeItemUseRequest = 489,
  // 0xBC24F0; KMST CP_PetUpdateExceptionListRequest.
  kPetUpdateExceptionListRequest = 490,
  // SendPetFoodItemUseRequestByPet 0x1679650; KMST CP_PetFoodItemUseRequest.
  kPetFoodItemUseRequest = 491,
  // sub_BC2600; KMST CP_PetOpenShop (same caller).
  kPetOpenShop = 492,
  // sub_160BB10; meaning unknown.
  kUnknown495 = 495,
  // CSkillPet::DoAction 0x60AEA0; KMST CP_SkillPetAction (same sender).
  kSkillPetAction = 496,
  // sub_60BEC0; meaning unknown.
  kUnknown497 = 497,
  // sub_160DCE0; meaning unknown.
  kUnknown502 = 502,
  // sub_D5E630; meaning unknown.
  kUnknown503 = 503,
  // sub_D50560; KMST CP_SummonedHit (encodes).
  kSummonedHit = 504,
  // sub_D482B0; KMST CP_SummonedSkill (encodes).
  kSummonedSkill = 505,
  // sub_D48B60; KMST CP_Remove (same caller).
  kRemove = 506,
  // CSummoned::TryDoingAttackForPvP 0xD48000; KMST CP_SummonedAttackPvP.
  kSummonedAttackPvP = 507,
  // sub_D48580; meaning unknown.
  kUnknown508 = 508,
  // sub_D5FAF0; meaning unknown.
  kUnknown509 = 509,
  // sub_15FC680; meaning unknown.
  kUnknown512 = 512,
  // sub_149C700; meaning unknown.
  kUnknownUserLocal513 = 513,
  // sub_15FB3F0; meaning unknown.
  kUnknown516 = 516,
  // sub_4D4E20; KMST CP_AndroidActionSet (same caller).
  kAndroidActionSet = 517,
  // sub_15FE940; meaning unknown.
  kUnknown520 = 520,
  // sub_8B5DC0; KMST CP_FoxManActionSetUseRequest (same caller).
  kFoxManActionSetUseRequest = 521,
  // sub_15FE340; meaning unknown.
  kUnknown524 = 524,
  // sub_73BCE0; meaning unknown.
  kUnknown525 = 525,
  // sub_73C130; meaning unknown.
  kUnknown526 = 526,
  // sub_73A9F0; meaning unknown.
  kUnknown527 = 527,
  // SaveQuickslotKeyMap 0xC13F20; KMST CP_QuickslotKeyMappedModified.
  kQuickslotKeyMappedModified = 529,
  // sub_152C360; KMST CP_PassiveskillInfoUpdate (same caller).
  kPassiveskillInfoUpdate = 530,
  // CWvsApp::SendCE sub_1656EC0; KMST CP_UpdateClientEnvironment; live log.
  kUpdateClientEnvironment = 531,
  // sub_8F9340; meaning unknown.
  kUnknown532 = 532,
  // sub_1498330; meaning unknown.
  kUnknownUserLocal533 = 533,
  // sub_14B75F0; meaning unknown.
  kUnknownUserLocal534 = 534,
  // CUIEgoEquip_Update 0xE98D60; meaning unknown.
  kUnknownUIEgoEquip536 = 536,
  // sub_E97530; meaning unknown.
  kUnknown537 = 537,
  // sub_E94250; KMST CP_EgoEquipCreateUpgradeItemCostRequest (same caller).
  kEgoEquipCreateUpgradeItemCostRequest = 538,
  // CUIEgoEquip_OnButtonClicked 0xE988C0; KMST CP_EgoEquipTalkRequest (order).
  kEgoEquipTalkRequest = 539,
  // DropItemOnUpgradeBox 0xE9AAE0; KMST CP_EgoEquipCheckUpdateItemRequest.
  kEgoEquipCheckUpdateItemRequest = 540,
  // sub_FFA580; KMST CP_InheritanceInfoRequest (order).
  kInheritanceInfoRequest = 541,
  // sub_FFA5F0; KMST CP_InheritanceUpgradeRequest (order).
  kInheritanceUpgradeRequest = 542,
  // sub_13230E0; KMST CP_MirrorReadingSelectBookRequest (order).
  kMirrorReadingSelectBookRequest = 543,
  // CUIMessenger::OnCreate 0x10C0840; KMST CP_LikePoint (order).
  kLikePoint = 544,
  // OnButtonClicked 0xE59D80; KMST CP_User10thStreamingURLRequest.
  kUser10thStreamingURLRequest = 545,
  // sub_16A0F20; KMST CP_UserUpdateMapleTVShowTime (same caller).
  kUserUpdateMapleTVShowTime = 546,
  // CUIStudyMakingSkill::Update 0x13242E0; KMST CP_MirrorStudyComplete.
  kMirrorStudyComplete = 548,
  // sub_149CE60; KMST CP_RequestArrowPlaterObj (encodes).
  kRequestArrowPlaterObj = 549,
  // sub_16D7F60; meaning unknown.
  kUnknown550 = 550,
  // sub_1281EE0; meaning unknown.
  kUnknownUIEventLotteryDlg551 = 551,
  // sub_1282090; meaning unknown.
  kUnknownUIEventLotteryDlg552 = 552,
  // sub_100ADC0; meaning unknown.
  kUnknown554 = 554,
  // 0x87B870; KMST CP_UserFieldAttackObjRequestBoarding.
  kUserFieldAttackObjRequestBoarding = 555,
  // 0x87B5C0; KMST CP_UserFieldAttackObjRequestGetOff.
  kUserFieldAttackObjRequestGetOff = 556,
  // CWvsContext::OnMonsterBattleSystemResult 0x1714250; KMST CP_MonsterBattle.
  kMonsterBattle = 557,
  // CUIBossArenaMatch::OnButtonClicked 0xE1C6F0; KMST CP_BossArenaMatchRequest.
  kBossArenaMatchRequest = 558,
  // sub_AB8240; KMST CP_MobUserControlSkillQPush (same caller).
  kMobUserControlSkillQPush = 560,
  // CMob::TryDoingUserControlSkill 0xAE91C0; KMST CP_MobUserControlSkillQPop.
  kMobUserControlSkillQPop = 561,
  // sub_AB4E30; meaning unknown.
  kUnknownField562 = 562,
  // sub_53D6B0; meaning unknown.
  kUnknownWvsContext564 = 564,
  // sub_DD9490; KMST CP_AttendanceEventRewardReq (same caller).
  kAttendanceEventRewardReq = 565,
  // OnButtonClicked 0xDDC5D0; KMST CP_UIAttendanceGhostChangeReq.
  kUIAttendanceGhostChangeReq = 566,
  // sub_724D70; KMST CP_EventUIReq (order).
  kEventUIReq = 567,
  // OnButtonClicked 0xDDB920; KMST CP_AttendanceEventSelectReward.
  kAttendanceEventSelectReward = 568,
  // sub_16E3980; KMST CP_UserSetCustomizeEffect (order).
  kUserSetCustomizeEffect = 569,
  // sub_14B4770; KMST CP_UserCustomizeEffectItemModify (order).
  kUserCustomizeEffectItemModify = 570,
  // TryFieldTransfer 0xF98A50; KMST CP_UserGrowthHelperRequest.
  kUserGrowthHelperRequest = 571,
  // sub_13EB030; meaning unknown.
  kUnknown572 = 572,
  // CUIMannequin::SendMannequinRequest 0x107A960; named after its sender.
  kUIMannequinSendMannequinRequest = 573,
  // CUIButterFlyCustomize::OnButtonClicked 0xE521B0; KMST CP_UserBufferFlyReq.
  kUserBufferFlyReq = 574,
  // sub_15178D0; KMST CP_UserNonTargetForceAtomAttack (order).
  kUserNonTargetForceAtomAttack = 575,
  // _OnButtonClicked_Exp 0x13D2CA0; KMST CP_UserRunScript.
  kUserRunScript = 576,
  // sub_132C500; KMST CP_CheckBossPartyByScript (order).
  kCheckBossPartyByScript = 577,
  // sub_1493EC0; KMST CP_SetGoToShineCityWaitField (order).
  kSetGoToShineCityWaitField = 578,
  // 0x129DB50; KMST CP_SetStarplanetMiniGameCustomizingOption.
  kSetStarplanetMiniGameCustomizingOption = 579,
  // sub_12B72B0; KMST CP_StarPlanetTrendShopSetAvatar (order).
  kStarPlanetTrendShopSetAvatar = 580,
  // sub_12B8660; KMST CP_StarPlanetTrendShopRestoreAvatar (order).
  kStarPlanetTrendShopRestoreAvatar = 581,
  // CWvsContext::GetStarPlanetRankerList 0x169F5B0; KMST CP_StarPlanetRequest.
  kStarPlanetRequest = 582,
  // sub_12A0B00; meaning unknown.
  kUnknown583 = 583,
  // sub_12A0A60; meaning unknown.
  kUnknown584 = 584,
  // sub_1298700; KMST CP_StarPlanetMatching_RegisterReq (same caller).
  kStarPlanetMatchingRegisterReq = 601,
  // OnDestroy 0x1298440; KMST CP_StarPlanetMatching_UnRegisterReq.
  kStarPlanetMatchingUnRegisterReq = 602,
  // sub_129A840; meaning unknown.
  kUnknownUIStarPlanetMatching604 = 604,
  // sub_12987C0; meaning unknown.
  kUnknownUIStarPlanetMatching605 = 605,
  // sub_1298600; meaning unknown.
  kUnknownUIStarPlanetMatching606 = 606,
  // sub_12A0100; meaning unknown.
  kUnknown610 = 610,
  // CUIStarPlanetInvitation::CheckInvitation 0xCFDE60; meaning unknown.
  kUnknownUIStarPlanetInvitation613 = 613,
  // sub_CFE0C0; meaning unknown.
  kUnknown614 = 614,
  // sub_153A1A0; KMST CP_UserFlameOrbRequest (encodes).
  kUserFlameOrbRequest = 617,
  // Update 0x1080E00; KMST CP_User_SADResultUI_Close.
  kUserSADResultUIClose = 618,
  // SendChangePacket 0x105B120; KMST CP_FreeLookChangeRequest.
  kFreeLookChangeRequest = 619,
  // OnFreeLookChangeUIOpen 0x1493C70; KMST CP_FreeLookChangeUIOpenFailed.
  kFreeLookChangeUIOpenFailed = 620,
  // sub_1261430; KMST CP_UserSmartPhoneCallRequest (order).
  kUserSmartPhoneCallRequest = 621,
  // sub_102E020; KMST CP_UserJaguarChangeRequest (order).
  kUserJaguarChangeRequest = 622,
  // sub_149E430; KMST CP_FPSLog (encodes).
  kFPSLog = 623,
  // sub_1544490; meaning unknown.
  kUnknownUserLocal625 = 625,
  // sub_57EDA0; meaning unknown.
  kUnknownPatrolMobMan626 = 626,
  // sub_1711870; meaning unknown.
  kUnknownWorldMapDlg627 = 627,
  // CUserLocal::TryDoingShootAttack 0x14F1E30; meaning unknown.
  kUnknownUserLocal628 = 628,
  // sub_1676DC0; meaning unknown.
  kUnknown629 = 629,
  // sub_1194B30; meaning unknown.
  kUnknown630 = 630,
  // sub_1494BB0; meaning unknown.
  kUnknown631 = 631,
  // sub_16769E0; meaning unknown.
  kUnknown632 = 632,
  // sub_14945C0; meaning unknown.
  kUnknown634 = 634,
  //  ; meaning unknown.
  kUnknown635 = 635,
  // sub_E06310; meaning unknown.
  kUnknown636 = 636,
  // sub_AE6B20; meaning unknown.
  kUnknownMob641 = 641,
  // sub_AB69E0; meaning unknown.
  kUnknown642 = 642,
  // sub_AB8FE0; meaning unknown.
  kUnknown643 = 643,
  // sub_A958C0; meaning unknown.
  kUnknown644 = 644,
  // sub_A958C0; meaning unknown.
  kUnknown645 = 645,
  // sub_AB6B70; meaning unknown.
  kUnknown646 = 646,
  // sub_AB6EA0; meaning unknown.
  kUnknown647 = 647,
  // sub_A94860; KMST CP_MobAttackMob (encodes).
  kMobAttackMob = 648,
  // MobDelaySkill::UpdateSequenceMode 0xACC4F0; KMST CP_MobSkillDelayEnd.
  kMobSkillDelayEnd = 649,
  // sub_AB7380; KMST CP_MobTimeBombEnd (order).
  kMobTimeBombEnd = 650,
  // sub_AB74F0; KMST CP_MobEscortCollision (order).
  kMobEscortCollision = 651,
  // sub_AB7590; KMST CP_MobRequestEscortInfo (order).
  kMobRequestEscortInfo = 652,
  // sub_AB7630; KMST CP_MobEscortStopEndRequest (order).
  kMobEscortStopEndRequest = 653,
  // sub_AE04D0; KMST CP_MobAreaAttackDisease (order).
  kMobAreaAttackDisease = 654,
  // sub_A9CA40; KMST CP_MobExplosionStart (order).
  kMobExplosionStart = 655,
  // sub_AB6790; KMST CP_MobLiftingEnd (order).
  kMobLiftingEnd = 656,
  // sub_AB77B0; KMST CP_MobUpdateFixedMoveDir (order).
  kMobUpdateFixedMoveDir = 657,
  // sub_AB7A30; KMST CP_MobCreateFireWalk (order).
  kMobCreateFireWalk = 658,
  // sub_AB7CB0; KMST CP_MobAfterDeadRequest (order).
  kMobAfterDeadRequest = 659,
  // CMob::DamageShareInfoUpdate 0xAB7E20; KMST CP_MobDamageShareInfo.
  kMobDamageShareInfo = 660,
  // sub_AB7D40; KMST CP_MobCreateAffectedArea (encodes).
  kMobCreateAffectedArea = 661,
  // sub_B584C0; meaning unknown.
  kUnknown664 = 664,
  // sub_B60120; meaning unknown.
  kUnknown665 = 665,
  // CReactorPool::HitGatherReactor 0xC1E710; KMST CP_ReactorHit (encodes).
  kReactorHit = 672,
  // CReactorPool::CheckClick 0xC20C50; KMST CP_ReactorClick (order).
  kReactorClick = 673,
  // sub_C1DDA0; KMST CP_ReactorRectInMob (order).
  kReactorRectInMob = 674,
  // CReactorPool::CheckOnkey 0xC1DAD0; KMST CP_ReactorOnKey (same sender).
  kReactorOnKey = 675,
  // sub_78DA40; meaning unknown.
  kUnknown677 = 677,
  // sub_167A310; meaning unknown.
  kUnknown680 = 680,
  // CField::DoSlashCommandAdmin 0x7BFFC0; KMST CP_EventStart (same caller).
  kEventStart = 683,
  // sub_856290; KMST CP_SnowBallHit (encodes).
  kSnowBallHit = 684,
  // sub_855D60; meaning unknown.
  kUnknown685 = 685,
  // sub_7DC870; meaning unknown.
  kUnknown686 = 686,
  // sub_7CF330; meaning unknown.
  kUnknown687 = 687,
  // sub_7F5CB0; meaning unknown.
  kUnknown688 = 688,
  // sub_112F500; meaning unknown.
  kUnknownUIMonsterCarnival691 = 691,
  // CUIFieldItem_OnMouseButton 0xF7F350; meaning unknown.
  kUnknownUIFieldItemInventory694 = 694,
  // sub_7DDAB0; meaning unknown.
  kUnknown696 = 696,
  // sub_1723B80; KMST CP_INVITE_PARTY_MATCH (encodes).
  kInvitePartyMatch = 698,
  // sub_1723630; meaning unknown.
  kUnknown699 = 699,
  // sub_17236A0; meaning unknown.
  kUnknown700 = 700,
  // sub_1723710; meaning unknown.
  kUnknownTabPartySearch701 = 701,
  // sub_1723780; meaning unknown.
  kUnknown702 = 702,
  // sub_17237F0; meaning unknown.
  kUnknown703 = 703,
  // CStage::OnSetField 0xCF6240; meaning unknown.
  kUnknownStage705 = 705,
  // sub_790480; meaning unknown.
  kUnknownField706 = 706,
  // sub_149BDE0; meaning unknown.
  kUnknownUserLocal707 = 707,
  // sub_149BDE0; meaning unknown.
  kUnknownUserLocal708 = 708,
  // sub_11AC690; meaning unknown.
  kUnknown710 = 710,
  // CRuneStoneMgrForClient::FindRuneStone 0xC3B140; KMST CP_RuneStoneUseReq.
  kRuneStoneUseReq = 711,
  // CRuneStoneMgrForClient::KeyInput 0xC3A700; KMST CP_RuneStoneSkillReq.
  kRuneStoneSkillReq = 712,
  // sub_7F8680; KMST CP_ObtacleAtomCollision (order).
  kObtacleAtomCollision = 713,
  // sub_613BD0; KMST CP_TimerGaugeTimeout (order).
  kTimerGaugeTimeout = 714,
  // SendHackCheckPacket 0x737260; KMST CP_FallingCatcherHackCheck.
  kFallingCatcherHackCheck = 715,
  // CUICookMiniGame::SetRewardPhase 0xE3A760; KMST CP_CookGameRequest.
  kCookGameRequest = 716,
  // CField_FPSMode::OnKey 0x7F1740; KMST CP_FPSModeExitRequest (same sender).
  kFPSModeExitRequest = 717,
  // sub_10E8CB0; meaning unknown.
  kUnknown718 = 718,
  // sub_12FFA00; meaning unknown.
  kUnknown719 = 719,
  // CUIRhythmGame::SetResult 0x11BED20; KMST CP_RhythmGame_HitNote.
  kRhythmGameHitNote = 721,
  // sub_842A20; KMST CP_RhythmGame_StartRegion (order).
  kRhythmGameStartRegion = 722,
  // sub_849E60; KMST CP_RhythmGame_EndRegion (encodes).
  kRhythmGameEndRegion = 723,
  // sub_849E60; meaning unknown.
  kUnknown724 = 724,
  // sub_11BFF80; meaning unknown.
  kUnknown725 = 725,
  // sub_842460; meaning unknown.
  kUnknown726 = 726,
  // sub_8424E0; meaning unknown.
  kUnknown727 = 727,
  // sub_11B98D0; meaning unknown.
  kUnknown728 = 728,
  // sub_838FD0; meaning unknown.
  kUnknown731 = 731,
  // sub_838DD0; meaning unknown.
  kUnknown732 = 732,
  // sub_824B20; meaning unknown.
  kUnknown735 = 735,
  // sub_824BC0; meaning unknown.
  kUnknown737 = 737,
  // CField_Piranha::Init 0x824EE0; KMST CP_PiranhaPrepare (same sender).
  kPiranhaPrepare = 738,
  // sub_DAA860; meaning unknown.
  kUnknown741 = 741,
  // sub_DAA860; meaning unknown.
  kUnknown742 = 742,
  // sub_DAA860; meaning unknown.
  kUnknown743 = 743,
  // CField_FallingStone::Update 0x7F00B0; meaning unknown.
  kUnknownField_FallingStone746 = 746,
  // OnObtacleAtomHitUser 0x7F0540; KMST CP_FallingStoneHpInfo.
  kFallingStoneHpInfo = 747,
  // CField_FallingStone::Init 0x7F11F0; KMST CP_FallingStonePrepare.
  kFallingStonePrepare = 748,
  // CField_Battlefield::OnMobHitUser 0x7D5B00; KMST CP_BattleFieldDamage.
  kBattleFieldDamage = 751,
  // CUIBossArenaSelect::OnBtnSelectBoss 0xE1F4A0; meaning unknown.
  kUnknownUIBossArenaSelect754 = 754,
  // sub_E1D930; KMST CP_BossArenaSelectDifficulty (same caller).
  kBossArenaSelectDifficulty = 756,
  // CUIBossArenaSelect::OnBtnReady 0xE1D7E0; KMST CP_BossArenaSelectConfirm.
  kBossArenaSelectConfirm = 757,
  // sub_DAA860; meaning unknown.
  kUnknown760 = 760,
  // sub_879F50; KMST CP_FieldAttackObjPushAct (encodes).
  kFieldAttackObjPushAct = 762,
  // sub_790DB0; meaning unknown.
  kUnknown763 = 763,
  // CUISoulDungeon::OnMouseButton 0x1278AC0; KMST CP_SoulItemUse (same sender).
  kSoulItemUse = 765,
  // sub_1274110; KMST CP_SoulItemUseVote (order).
  kSoulItemUseVote = 766,
  // OnButtonClicked 0x127C0B0; KMST CP_SoulDungeon_Summon_SoulBoss.
  kSoulDungeonSummonSoulBoss = 767,
  // OnMobHitUser 0x85D7E0; KMST CP_SpaceMoonRabbitDamage.
  kSpaceMoonRabbitDamage = 771,
  // sub_FE5D70; meaning unknown.
  kUnknown774 = 774,
  // sub_FE5D70; meaning unknown.
  kUnknown775 = 775,
  // sub_86F0E0; meaning unknown.
  kUnknown778 = 778,
  // sub_8753D0; meaning unknown.
  kUnknown779 = 779,
  // sub_86BCB0; meaning unknown.
  kUnknown781 = 781,
  // sub_86BCB0; meaning unknown.
  kUnknown782 = 782,
  // CField_HundredOXQuiz::ModifyRectEvent 0x802980; KMST CP_HOxQuizSelected.
  kHOxQuizSelected = 785,
  // sub_862F50; meaning unknown.
  kUnknownUIMissionRps788 = 788,
  // CUIMissionRps::OnResult 0x862C10; KMST CP_SPRpsGameAnswer (same sender).
  kSPRpsGameAnswer = 789,
  // CUIMissionRps_OnButtonClicked 0x863200; meaning unknown.
  kUnknownUIMissionRps790 = 790,
  // sub_8504D0; meaning unknown.
  kUnknown793 = 793,
  // CField_SideScrollFlyShooting_OnKey 0x8506F0; meaning unknown.
  kUnknownField794 = 794,
  // CField_SideScrollFlyShooting_OnMouseButton 0x850230; meaning unknown.
  kUnknownField795 = 795,
  // sub_88ABB0; meaning unknown.
  kUnknown798 = 798,
  // sub_88ABB0; meaning unknown.
  kUnknown799 = 799,
  // sub_897460; meaning unknown.
  kUnknownUIStarPlanetHundredRps800 = 800,
  // sub_885550; meaning unknown.
  kUnknown801 = 801,
  // CUIStarPlanetGroupDance_OnButtonClicked 0x885470; meaning unknown.
  kUnknownUIStarPlanetGroupDance802 = 802,
  // sub_7F4200; meaning unknown.
  kUnknown804 = 804,
  // sub_7F4200; meaning unknown.
  kUnknown805 = 805,
  // sub_F8EC80; meaning unknown.
  kUnknown807 = 807,
  // CVoyageField_SendCommerciOutRequest0 0x84B980; v176 COMMERCI_OUT_REQUEST.
  kCommerciOutRequest = 808,
  // sub_826480; meaning unknown.
  kUnknown809 = 809,
  // sub_131D7F0; meaning unknown.
  kUnknown812 = 812,
  // sub_131D890; meaning unknown.
  kUnknown813 = 813,
  // sub_867320; meaning unknown.
  kUnknown815 = 815,
  // sub_5BA6D0; meaning unknown.
  kUnknownWvsApp820 = 820,
  // sub_5BCC10; meaning unknown.
  kUnknown821 = 821,
  // sub_5C8110; meaning unknown.
  kUnknown822 = 822,
  // sub_5BE0D0; meaning unknown.
  kUnknown824 = 824,
  // sub_5DEA50; meaning unknown.
  kUnknownCashShop825 = 825,
  // sub_5DEA50; meaning unknown.
  kUnknownCashShop826 = 826,
  // sub_5BD580; meaning unknown.
  kUnknown827 = 827,
  // sub_5C71E0; meaning unknown.
  kUnknown828 = 828,
  // sub_5BAA20; meaning unknown.
  kUnknown829 = 829,
  // sub_5BD980; meaning unknown.
  kUnknown830 = 830,
  // sub_11B20F0; meaning unknown.
  kUnknown835 = 835,
  // 0x11B0430; meaning unknown.
  kUnknown836 = 836,
  // sub_11ADED0; meaning unknown.
  kUnknown837 = 837,
  // sub_11ADFF0; meaning unknown.
  kUnknown838 = 838,
  // sub_608580; KMST CP_RequestClassCompetitionAuthKey (same caller).
  kRequestClassCompetitionAuthKey = 843,
  // sub_14015B0; KMST CP_RequestWebBoardAuthKey (same caller).
  kRequestWebBoardAuthKey = 844,
  // CUIIronBox::OnClickGet 0x100D340; KMST CP_IronBoxEvent (same sender).
  kIronBoxEvent = 845,
  // CUIGoldHammer_OnButtonClicked 0xF93430; KMST CP_GoldHammerRequest.
  kGoldHammerRequest = 847,
  // CUIGoldHammer::Update 0xF91810; meaning unknown.
  kUnknownUIGoldHammer848 = 848,
  // sub_F919F0; meaning unknown.
  kUnknown849 = 849,
  // sub_584D70; meaning unknown.
  kUnknownUIBattleRecord852 = 852,
  // CMonsterFarm::SendInsertObject 0xB31430; KMST CP_InsertFarmObject.
  kInsertFarmObject = 855,
  // CMonsterFarm::DeleteObject 0xB2E400; KMST CP_DeleteFarmObject (order).
  kDeleteFarmObject = 856,
  // CMonsterFarm::InsertRoadTile 0xB24B90; KMST CP_InsertFarmTile.
  kInsertFarmTile = 857,
  // CMonsterFarm::DeleteRoadTile 0xB24D90; KMST CP_DeleteFarmTile.
  kDeleteFarmTile = 858,
  // CMonsterFarm::OpenShopUI 0xB26CC0; KMST CP_TransferFarmField (same sender).
  kTransferFarmField = 859,
  // CUIFarmShop::ProcessBuyObject 0xF7C5E0; KMST CP_BuyFarmObject (order).
  kBuyFarmObject = 860,
  // CUIObjectContext::OnButtonClicked 0xF33D60; KMST CP_SelFarmObject.
  kSelFarmObject = 861,
  // CUIFarmShop::ProcessBuyObject 0xF7C5E0; KMST CP_MyHouseUpgrade (order).
  kMyHouseUpgrade = 862,
  // CUIConsole::TryChatMsgSlash 0xF083B0; KMST CP_FarmAdminCommand.
  kFarmAdminCommand = 863,
  // sub_F6DD40; KMST CP_RequestQuestComplete (order).
  kRequestQuestComplete = 864,
  // sub_F705E0; KMST CP_CheckFarmName (order).
  kCheckFarmName = 865,
  // CMonsterFarm::UpdateAutoHarvest 0xB2E260; KMST CP_RequestInteractObject.
  kRequestInteractObject = 866,
  // CUIFarmInvenBar::ProcessConsumeItem 0xF30C80; KMST CP_RequestConsumeObject.
  kRequestConsumeObject = 867,
  // CMonsterFarm::ProcessQuestIcon 0xB27230; KMST CP_RequestClickNpc.
  kRequestClickNpc = 868,
  // CUIFarmLabortory::OnMouseButton 0xF4A5A0; KMST CP_RequestRandomFarm.
  kRequestRandomFarm = 869,
  // CUIFarmChat_OnButtonClicked 0xF06A60; KMST CP_RequestFarmVisit (order).
  kRequestFarmVisit = 870,
  // CUIFarmChat_OnButtonClicked 0xF06A60; KMST CP_RequestAddFarmFriend (order).
  kRequestAddFarmFriend = 871,
  // 0xF351B0; KMST CP_FarmInGameFriendRequest.
  kFarmInGameFriendRequest = 872,
  // 0xF351B0; KMST CP_RequestDeleteFarmFriend.
  kRequestDeleteFarmFriend = 873,
  // sub_F2AB80; KMST CP_RequestAddBlackList (order).
  kRequestAddBlackList = 874,
  // 0xF351B0; KMST CP_RequestDeleteBlackList.
  kRequestDeleteBlackList = 875,
  // CUIFarmTargetContext_OnButtonClicked 0xF351B0; KMST CP_RequestFarmInfoUI.
  kRequestFarmInfoUI = 876,
  // sub_F702D0; KMST CP_CheckFarmNameByConsume (order).
  kCheckFarmNameByConsume = 877,
  // CUIFarmProfile_OnButtonClicked 0xF32C90; KMST CP_RequestAutoHarvest.
  kRequestAutoHarvest = 878,
  // CUIFarmProfile_OnButtonClicked 0xF32C90; KMST CP_RequestSoulRecharge.
  kRequestSoulRecharge = 879,
  // sub_F2AB80; KMST CP_RequestTranferFarmByName (order).
  kRequestTranferFarmByName = 880,
  // sub_B32E30; KMST CP_MyFarmMonsterRequest (order).
  kMyFarmMonsterRequest = 881,
  // CUIFarmFusion::OnButtonClicked 0xF3B390; KMST CP_FarmMonsterCombine.
  kFarmMonsterCombine = 882,
  // CMonsterFarm::OnConsumeObject 0xB302E0; KMST CP_FarmMonsterSetNameRequest.
  kFarmMonsterSetNameRequest = 883,
  // CMonsterFarm::ProcessMonsterCare 0xB20DF0; KMST CP_FarmMonsterCare.
  kFarmMonsterCare = 884,
  // CMonsterFarm::ProcessMonsterPlay 0xB20FF0; KMST CP_FarmMonsterPlay.
  kFarmMonsterPlay = 885,
  // sub_B227E0; KMST CP_FarmMonsterRelease (order).
  kFarmMonsterRelease = 886,
  // OnButtonClicked 0xF56740; KMST CP_FarmMonsterSearchRequest.
  kFarmMonsterSearchRequest = 887,
  // SendMonsterPosition 0x759B00; KMST CP_FarmMonsterPosRecode.
  kFarmMonsterPosRecode = 888,
  // sub_B20680; KMST CP_FarmMonsterLockerRequest (order).
  kFarmMonsterLockerRequest = 889,
  // sub_B31C50; KMST CP_FarmMonsterLifeExtend (order).
  kFarmMonsterLifeExtend = 890,
  // CUIFarmProfile::OnMouseButton 0xF325E0; KMST CP_PhotoUpdate (order).
  kPhotoUpdate = 891,
  // CFarmUser::GetPhoto 0x77CCE0; KMST CP_PhotoGetRequest (same sender).
  kPhotoGetRequest = 892,
  // sub_F66220; KMST CP_MyHomeSendNoticeRequest (order).
  kMyHomeSendNoticeRequest = 893,
  // sub_777820; KMST CP_MyHomeLoadMainLogRequest (order).
  kMyHomeLoadMainLogRequest = 894,
  // sub_F60BB0; KMST CP_MyHomeDeleteLogRequest (order).
  kMyHomeDeleteLogRequest = 895,
  // CFarmChatMan::SendChatMsgFarmWhisper 0x749820; KMST CP_FarmWhisper.
  kFarmWhisper = 896,
  // sub_F47420; KMST CP_FarmGroupMessage (order).
  kFarmGroupMessage = 897,
  // sub_74D470; KMST CP_RequestFarmFriendRecommend (order).
  kRequestFarmFriendRecommend = 898,
  // sub_779710; KMST CP_FarmRequestInGameInfoSet (order).
  kFarmRequestInGameInfoSet = 899,
  // CUIFarmProfile::OnMouseButton 0xF325E0; KMST CP_FarmRequestInGameInfoMod.
  kFarmRequestInGameInfoMod = 900,
  // CFarmUser::SendRequestFriendInfo 0x777B20; KMST CP_RequestFarmFriendInfo.
  kRequestFarmFriendInfo = 901,
  // sub_F36250; meaning unknown.
  kUnknown903 = 903,
  // sub_901860; meaning unknown.
  kUnknown910 = 910,
  // sub_9018E0; meaning unknown.
  kUnknown911 = 911,
  // sub_901B80; meaning unknown.
  kUnknown912 = 912,
  // sub_1059AF0; meaning unknown.
  kUnknown917 = 917,
  // sub_11C0BA0; meaning unknown.
  kUnknown918 = 918,
  // sub_11B60C0; meaning unknown.
  kUnknown919 = 919,
  // sub_F82A00; meaning unknown.
  kUnknown920 = 920,
  // sub_13FE290; meaning unknown.
  kUnknown922 = 922,
  // CUICommerce_SendShipmentRequest 0x11C6AE0; v176 COMMERCI_WARP.
  kCommerciWarp = 923,
  // sub_1056D20; meaning unknown.
  kUnknown924 = 924,
  // sub_16FFBA0; meaning unknown.
  kUnknown925 = 925,
  // sub_E59EC0; meaning unknown.
  kUnknown926 = 926,
  // sub_1418CF0; meaning unknown.
  kUnknown927 = 927,
  // sub_EC69C0; meaning unknown.
  kUnknown928 = 928,
  // COutPacket::COutPacket 0xBA3E70; meaning unknown.
  kUnknownWvsContext2147483647 = 2147483647,
};

enum class Server : int32_t {
  // Not found in CLogin::OnPacket 0x9E18F0.
  kAuthServer = kUnknownOpcode,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCheckPasswordResult 0x9DD2B0.
  kCheckPasswordResult = 0,
  // CLogin::OnPacket -> sub_9DE3A0 0x9DE3A0; meaning unknown.
  kUnknownLogin1 = 1,
  // CLogin::OnAccountInfoResult 0x9DEA70; KMST LP_AccountInfoResult.
  kAccountInfoResult = 2,
  // 0x9D1660; KMST LP_CreateMapleAccountResult (same handler).
  kCreateMapleAccountResult = 3,
  // CLogin::OnPacket 0x9E18F0 case 4 -> sub_9CEFE0 (clears CLogin+908).
  kCheckUserLimitResult = 4,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnSetAccountResult 0x9D4B80.
  kSetAccountResult = 5,
  // CLogin_OnConfirmEULAResult 0x9D1E20; named after its handler.
  kConfirmEULAResult = 6,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnCheckPinCodeResult 0x9DB3B0.
  kCheckPinCodeResult = 7,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnUpdatePinCodeResult 0x9CF4F0.
  kUpdatePinCodeResult = 8,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnWorldInformation 0x9D8650.
  kWorldInformation = 9,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnSelectWorldResult 0x9DF240.
  kSelectWorldResult = 10,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnSelectCharacterResult 0x9E0480.
  kSelectCharacterResult = 11,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCheckDuplicatedIDResult 0x9D41F0.
  kCheckDuplicatedIDResult = 12,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCreateNewCharacterResult 0x9D8AD0.
  kCreateNewCharacterResult = 13,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnDeleteCharacterResult 0x9DFEF0.
  kDeleteCharacterResult = 14,
  // 0x9D1800; KMST LP_ReservedDeleteCharacterResult (same handler).
  kReservedDeleteCharacterResult = 15,
  // 0x9CF020; KMST LP_ReservedDeleteCharacterCancelResult (same handler).
  kReservedDeleteCharacterCancelResult = 16,
  // ProcessPacket 0x612E90 VM trace: Decode4 only (KMST OnSetCharacterID).
  kSetCharacterID = 17,
  // ProcessPacket 0x612E90 -> CClientSocket_OnMigrateCommand 0x60EB70.
  kMigrateCommand = 18,
  // ProcessPacket 0x612E90 -> CClientSocket_VmHandler19 0x612B60.
  kUnknownSocket19 = 19,
  // ProcessPacket 0x612E90 -> OnAuthenCodeChanged 0x60DF50.
  kAuthenCodeChanged = 20,
  // ProcessPacket 0x612E90 VM trace: Decode4 (KMST OnAuthenMessage).
  kAuthenMessage = 21,
  // ProcessPacket 0x612E90 VM: CSecurityClient::OnPacket (KMST 22).
  kSecurityPacket = 22,
  // ProcessPacket 0x612E90 VM (emulated): accepts tid ^ 0x33 ^ 0x17.
  kPrivateServerAuth = 23,
  // CLogin::OnPacket -> sub_9CF2B0 0x9CF2B0; meaning unknown.
  kUnknownLogin24 = 24,
  // CLogin::OnChangeSPWResult 0x9CF160; KMST LP_ChangeSPWResult (same handler).
  kChangeSPWResult = 25,
  // ProcessPacket 0x612E90 VM trace: Decode1, 0 disconnects.
  kCheckCrcResult = 27,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnLatestConnectedWorld 0x9CEF90.
  kLatestConnectedWorld = 28,
  // CLogin::OnRecommendWorldMessage 0x9D4100; KMST LP_RecommendWorldMessage.
  kRecommendWorldMessage = 29,
  // CLogin::OnPacket -> CLogin::OnAlbaResult 0x9DCFD0; named after its handler.
  kAlbaResult = 30,
  // 0x9CD650; KMST LP_NotifyCenterAndGameAreConnected (same handler).
  kNotifyCenterAndGameAreConnected = 31,
  // CLogin::OnSetPhysicalWorldID 0x9CF910; KMST LP_SetPhysicalWorldID.
  kSetPhysicalWorldID = 32,
  // CLogin::OnSetClientKey 0x9CF940; KMST LP_SetClientKey (same handler).
  kSetClientKey = 33,
  // ProcessPacket 0x612E90 trace -> CClientSocket_OnCheckAliveAck 0x612C70.
  kAliveReq = 34,
  // CLogin::OnSetAutoSelectedWorld 0x9D4FF0; KMST LP_SetAutoSelectedWorld.
  kSetAutoSelectedWorld = 35,
  // CLogin::OnPacket -> nullsub_258 0x9CF930; meaning unknown.
  kUnknownLogin36 = 36,
  // CLogin::OnPacket -> sub_9CF9D0 0x9CF9D0; meaning unknown.
  kUnknownLogin39 = 39,
  // CLogin::OnPacket -> sub_9CFA50 0x9CFA50; meaning unknown.
  kUnknownLogin40 = 40,
  // CLogin::OnCheckSPWResult 0x9D4550; KMST LP_CheckSPWResult (same handler).
  kCheckSPWResult = 41,
  // CWvsContext::OnInventoryOperation 0x1708820; KMST LP_InventoryOperation.
  kInventoryOperation = 42,
  // CWvsContext::OnInventoryGrow 0x16DD6E0; KMST LP_InventoryGrow.
  kInventoryGrow = 43,
  // CWvsContext::OnStatChanged 0x170D6F0; KMST LP_StatChanged (same handler).
  kStatChanged = 44,
  // CWvsContext::OnTemporaryStatSet 0x16F0B50; KMST LP_TemporaryStatSet.
  kTemporaryStatSet = 45,
  // CWvsContext::OnTemporaryStatReset 0x16D3660; KMST LP_TemporaryStatReset.
  kTemporaryStatReset = 46,
  // CWvsContext::OnForcedStatSet 0x16CC730; KMST LP_ForcedStatSet.
  kForcedStatSet = 47,
  // CWvsContext::OnForcedStatReset 0x16CC760; KMST LP_ForcedStatReset.
  kForcedStatReset = 48,
  // 0x16FF570; KMST LP_ChangeSkillRecordResult (same handler).
  kChangeSkillRecordResult = 49,
  // 0x16DEA40; KMST LP_ChangeStealMemoryResult (same handler).
  kChangeStealMemoryResult = 50,
  // 0x16D7CF0; KMST LP_UserDamageOnFallingCheck (same handler).
  kUserDamageOnFallingCheck = 51,
  // 0x16D7E20; KMST LP_PersonalShopBuyCheck (same handler).
  kPersonalShopBuyCheck = 52,
  // 0x16DF350; KMST LP_ResultStealSkillList (same handler).
  kResultStealSkillList = 53,
  // CWvsContext::OnSkillUseResult 0x16CF270; KMST LP_SkillUseResult.
  kSkillUseResult = 54,
  // CWvsContext::OnExclRequest 0x16CC780; KMST LP_ExclRequest (same handler).
  kExclRequest = 55,
  // CWvsContext_OnPacket -> sub_16DF600 0x16DF600; meaning unknown.
  kUnknownWvs56 = 56,
  // 0x16F4A50; KMST LP_GivePopularityResult (same handler).
  kGivePopularityResult = 57,
  // CWvsContext::OnMessage 0x1706F20; KMST LP_Message (same handler).
  kMessage = 58,
  // CWvsContext_OnPacket -> sub_16CC790 0x16CC790; meaning unknown.
  kUnknownWvs59 = 59,
  // CWvsContext::OnMemoResult 0x1700370; KMST LP_MemoResult (same handler).
  kMemoResult = 60,
  // CWvsContext::OnMapTransferResult 0x16DFAA0; KMST LP_MapTransferResult.
  kMapTransferResult = 61,
  // CWvsContext::OnAntiMacroResult 0x16F80C0; KMST LP_AntiMacroResult.
  kAntiMacroResult = 62,
  // CWvsContext::OnAntiMacroBombResult 0x16F7EB0; KMST LP_AntiMacroBombResult.
  kAntiMacroBombResult = 63,
  // CWvsContext::OnClaimResult 0x16E03C0; KMST LP_ClaimResult (same handler).
  kClaimResult = 65,
  // 0x16CF5F0; KMST LP_SetClaimSvrAvailableTime (same handler).
  kSetClaimSvrAvailableTime = 66,
  // 0x16CF620; KMST LP_ClaimSvrStatusChanged (same handler).
  kClaimSvrStatusChanged = 67,
  // CWvsContext::OnStarPlanetUserCount 0x1676800; KMST LP_StarPlanetUserCount.
  kStarPlanetUserCount = 68,
  // CWvsContext::OnSetTamingMobInfo 0x16D54E0; KMST LP_SetTamingMobInfo.
  kSetTamingMobInfo = 69,
  // CWvsContext::OnQuestClear 0x16EFB20; KMST LP_QuestClear (same handler).
  kQuestClear = 70,
  // 0x17007D0; KMST LP_EntrustedShopCheckResult (same handler).
  kEntrustedShopCheckResult = 71,
  // 0x16F0410; KMST LP_SkillLearnItemResult (same handler).
  kSkillLearnItemResult = 72,
  // 0x16D9450; KMST LP_SkillResetItemResult (same handler).
  kSkillResetItemResult = 73,
  // 0x16D9560; KMST LP_AbilityResetItemResult (same handler).
  kAbilityResetItemResult = 74,
  // CWvsContext::OnExpConsumeItemResult 0x16D32B0; named after its handler.
  kExpConsumeItemResult = 75,
  // CWvsContext_OnPotionPotResult 0x16DEDE0; named after its handler.
  kPotionPotResult = 76,
  // CWvsContext_OnPacket -> sub_16D9670 0x16D9670; meaning unknown.
  kUnknownWvs78 = 78,
  // CWvsContext_OnPacket -> sub_16CE800 0x16CE800; meaning unknown.
  kUnknownWvs79 = 79,
  // CWvsContext_OnPacket -> sub_16D97A0 0x16D97A0; meaning unknown.
  kUnknownWvs80 = 80,
  // CWvsContext::OnCharSlotIncResult 0x16D98B0; named after its handler.
  kCharSlotIncResult = 81,
  // CWvsContext::OnGatherItemResult 0x16CF1F0; KMST LP_GatherItemResult.
  kGatherItemResult = 82,
  // CWvsContext::OnSortItemResult 0x16CF220; KMST LP_SortItemResult.
  kSortItemResult = 83,
  // CWvsContext_OnReportUserResult 0x16F9CC0; named after its handler.
  kReportUserResult = 85,
  // CWvsContext_OnPacket -> sub_16DA860 0x16DA860; meaning unknown.
  kUnknownWvs87 = 87,
  // CWvsContext_OnPacket -> sub_16CF400 0x16CF400; meaning unknown.
  kUnknownWvs88 = 88,
  // CWvsContext_OnPacket -> sub_165D6B0 0x165D6B0; meaning unknown.
  kUnknownWvs89 = 89,
  // CWvsContext_OnPacket -> sub_1663E50 0x1663E50; meaning unknown.
  kUnknownWvs90 = 90,
  // CWvsContext::OnCharacterInfo 0x17071B0; KMST LP_CharacterInfo.
  kCharacterInfo = 92,
  // CWvsContext::OnPartyResult 0x1726170; KMST LP_PartyResult (same handler).
  kPartyResult = 93,
  // 0x1722670; KMST LP_PartyMemberCandidateResult (same handler).
  kPartyMemberCandidateResult = 94,
  // 0x1723CC0; KMST LP_PartyCandidateResult (same handler).
  kPartyCandidateResult = 95,
  // 0x1722690; KMST LP_IntrusionFriendCandidateResult (same handler).
  kIntrusionFriendCandidateResult = 96,
  // 0x17226B0; KMST LP_IntrusionLobbyCandidateResult (same handler).
  kIntrusionLobbyCandidateResult = 97,
  // sub_16BCB90 0x16BCB90; KMST LP_ExpeditionRequest (order).
  kExpeditionRequest = 98,
  // CWvsContext::OnExpedtionResult 0x1722F20; named after its handler.
  kExpedtionResult = 100,
  // CWvsContext::OnFriendResult 0x1728380; KMST LP_FriendResult (same handler).
  kFriendResult = 101,
  // CWvsContext::OnStarFriendResult 0x17294C0; KMST LP_StarFriendResult.
  kStarFriendResult = 102,
  // 0x1723D40; KMST LP_LoadAccountIDOfCharacterFriendResult (same handler).
  kLoadAccountIDOfCharacterFriendResult = 103,
  // CWvsContext::OnGuildRequest 0x1718BF0; KMST LP_GuildRequest (same handler).
  kGuildRequest = 104,
  // CWvsContext::OnGuildResult 0x171B250; KMST LP_GuildResult (same handler).
  kGuildResult = 105,
  // CWvsContext::OnAllianceResult 0x171E520; KMST LP_AllianceResult.
  kAllianceResult = 106,
  // CWvsContext::OnTownPortal 0x16CF2B0; KMST LP_TownPortal (same handler).
  kTownPortal = 107,
  // CWvsContext_OnPacket -> sub_16CF390 0x16CF390; meaning unknown.
  kUnknownWvs108 = 108,
  // CWvsContext_OnPacket -> sub_165D610 0x165D610; meaning unknown.
  kUnknownWvs109 = 109,
  // CWvsContext::OnBroadcastMsg 0x16F4DE0; KMST LP_BroadcastMsg (same handler).
  kBroadcastMsg = 110,
  // CWvsContext::OnIncubatorResult 0x16F8860; KMST LP_IncubatorResult.
  kIncubatorResult = 112,
  // 0x168B3E0; KMST LP_IncubatorHotItemResult (same handler).
  kIncubatorHotItemResult = 113,
  // CWvsContext::OnShopScannerResult 0x16F9550; KMST LP_ShopScannerResult.
  kShopScannerResult = 114,
  // CWvsContext::OnShopLinkResult 0x16CD020; KMST LP_ShopLinkResult.
  kShopLinkResult = 115,
  // CWvsContext::OnAuctionResult 0x16CD060; KMST LP_AuctionResult.
  kAuctionResult = 116,
  // CWvsContext::OnAuctionMessage 0x16F9B80; KMST LP_AuctionMessage.
  kAuctionMessage = 117,
  // CWvsContext::OnMarriageRequest 0x16E0AA0; KMST LP_MarriageRequest.
  kMarriageRequest = 118,
  // CWvsContext::OnMarriageResult 0x16E0C90; KMST LP_MarriageResult.
  kMarriageResult = 119,
  // CWvsContext::OnWeddingGiftResult 0x16CE150; KMST LP_WeddingGiftResult.
  kWeddingGiftResult = 120,
  // 0x1662F60; v176 NOTIFY_MARRIED_PARTNER_MAP_TRANSFER (order).
  kNotifyMarriedPartnerMapTransfer = 121,
  // CWvsContext::OnCashPetFoodResult 0x16D5370; KMST LP_CashPetFoodResult.
  kCashPetFoodResult = 122,
  // 0x16A9400; KMST LP_CashPetPickUpOnOffResult (same handler).
  kCashPetPickUpOnOffResult = 123,
  // 0x16758E0; KMST LP_CashPetSkillSettingResult (same handler).
  kCashPetSkillSettingResult = 124,
  // 0x16A9540; KMST LP_CashLookChangeResult (same handler).
  kCashLookChangeResult = 125,
  // CWvsContext::OnCashPetDyeingResult 0x16891B0; KMST LP_CashPetDyeingResult.
  kCashPetDyeingResult = 126,
  // CWvsContext::OnSetWeekEventMessage 0x16F0850; KMST LP_SetWeekEventMessage.
  kSetWeekEventMessage = 127,
  // 0x16CF250; KMST LP_SetPotionDiscountRate (same handler).
  kSetPotionDiscountRate = 128,
  // CWvsContext::OnBridleMobCatchFail 0x16A2B70; KMST LP_BridleMobCatchFail.
  kBridleMobCatchFail = 129,
  // CWvsContext_OnPacket -> sub_1662F90 0x1662F90; meaning unknown.
  kUnknownWvs130 = 130,
  // CWvsContext_OnPacket -> sub_165D030 0x165D030; meaning unknown.
  kUnknownWvs131 = 131,
  // CWvsContext_OnPacket -> sub_165D050 0x165D050; meaning unknown.
  kUnknownWvs133 = 133,
  // CWvsContext::OnMonsterBookSetCard 0x16B3EB0; KMST LP_MonsterBookSetCard.
  kMonsterBookSetCard = 134,
  // CWvsContext_OnPacket -> sub_1662F00 0x1662F00; meaning unknown.
  kUnknownWvs135 = 135,
  // CWvsContext_OnPacket -> sub_1663DC0 0x1663DC0; meaning unknown.
  kUnknownWvs136 = 136,
  // CWvsContext_OnPacket -> sub_16ACA70 0x16ACA70; meaning unknown.
  kUnknownWvs137 = 137,
  // CWvsContext_OnPacket -> sub_16ACCA0 0x16ACCA0; meaning unknown.
  kUnknownWvs138 = 138,
  // CWvsContext_OnPacket -> sub_1690280 0x1690280; meaning unknown.
  kUnknownWvs139 = 139,
  // 0x16CE7A0; named after its handler.
  kMonsterBookSetActivationResult = 140,
  // CWvsContext_OnPacket -> sub_1662F30 0x1662F30; meaning unknown.
  kUnknownWvs141 = 141,
  // CWvsContext_OnPacket -> sub_1663500 0x1663500; meaning unknown.
  kUnknownWvs142 = 142,
  // CWvsContext_OnPacket -> sub_1687170 0x1687170; meaning unknown.
  kUnknownWvs143 = 143,
  // CWvsContext_OnPacket -> sub_1687240 0x1687240; meaning unknown.
  kUnknownWvs144 = 144,
  // 0x1687310; KMST LP_WebBoardAuthkeyUpdate (same handler).
  kWebBoardAuthkeyUpdate = 145,
  // CWvsContext::OnSessionValue 0x16A6E80; KMST LP_SessionValue (same handler).
  kSessionValue = 146,
  // CWvsContext::OnPartyValue 0x16874F0; KMST LP_PartyValue (same handler).
  kPartyValue = 147,
  // CWvsContext::OnFieldSetVariable 0x1687650; KMST LP_FieldSetVariable.
  kFieldSetVariable = 148,
  // CWvsContext::OnFieldValue 0x16873F0; KMST LP_FieldValue (same handler).
  kFieldValue = 149,
  // CWvsContext::OnBonusExpRateChanged 0x16A7DD0; KMST LP_BonusExpRateChanged.
  kBonusExpRateChanged = 150,
  // CWvsContext_OnPotionDiscountItemNotice 0x16AD780; named after its handler.
  kPotionDiscountItemNotice = 151,
  // CWvsContext::OnFamilyChartResult 0x17164B0; KMST LP_FamilyChartResult.
  kFamilyChartResult = 152,
  // CWvsContext::OnFamilyInfoResult 0x1716B20; KMST LP_FamilyInfoResult.
  kFamilyInfoResult = 153,
  // CWvsContext::OnFamilyResult 0x1717340; KMST LP_FamilyResult (same handler).
  kFamilyResult = 154,
  // CWvsContext::OnFamilyJoinRequest 0x1716BC0; KMST LP_FamilyJoinRequest.
  kFamilyJoinRequest = 155,
  // 0x1717880; KMST LP_FamilyJoinRequestResult (same handler).
  kFamilyJoinRequestResult = 156,
  // CWvsContext::OnFamilyJoinAccepted 0x17179F0; KMST LP_FamilyJoinAccepted.
  kFamilyJoinAccepted = 157,
  // CWvsContext::OnFamilyPrivilegeList 0x1716D50; KMST LP_FamilyPrivilegeList.
  kFamilyPrivilegeList = 158,
  // 0x1717AE0; KMST LP_FamilyFamousPointIncResult (same handler).
  kFamilyFamousPointIncResult = 159,
  // 0x1716F10; KMST LP_FamilyNotifyLoginOrLogout (same handler).
  kFamilyNotifyLoginOrLogout = 160,
  // CWvsContext::OnFamilySetPrivilege 0x1716740; KMST LP_FamilySetPrivilege.
  kFamilySetPrivilege = 161,
  // CWvsContext::OnFamilySummonRequest 0x1717020; KMST LP_FamilySummonRequest.
  kFamilySummonRequest = 162,
  // CWvsContext::OnNotifyLevelUp 0x16A7F60; KMST LP_NotifyLevelUp.
  kNotifyLevelUp = 163,
  // CWvsContext::OnNotifyWedding 0x16A81A0; KMST LP_NotifyWedding.
  kNotifyWedding = 164,
  // CWvsContext::OnNotifyJobChange 0x16A8350; KMST LP_NotifyJobChange.
  kNotifyJobChange = 165,
  // CWvsContext_OnPacket -> sub_16E1650 0x16E1650; meaning unknown.
  kUnknownWvs167 = 167,
  // CWvsContext_OnPacket -> sub_16E5540 0x16E5540; meaning unknown.
  kUnknownWvs168 = 168,
  // CWvsContext_OnPacket -> sub_16E5720 0x16E5720; meaning unknown.
  kUnknownWvs169 = 169,
  // CWvsContext_OnPacket -> sub_16E5900 0x16E5900; meaning unknown.
  kUnknownWvs170 = 170,
  // CWvsContext_OnPacket -> sub_16E5A10 0x16E5A10; meaning unknown.
  kUnknownWvs171 = 171,
  // CWvsContext_OnPacket -> sub_16D1A90 0x16D1A90; meaning unknown.
  kUnknownWvs172 = 172,
  // CWvsContext_OnNewYearCardResult 0x16E5E40; named after its handler.
  kNewYearCardResult = 173,
  // CWvsContext_OnBlessingOfGreatnessResult 0x16E65B0; named after its handler.
  kBlessingOfGreatnessResult = 174,
  // CWvsContext_OnPacket -> sub_1715C50 0x1715C50; meaning unknown.
  kUnknownWvs176 = 176,
  // CWvsContext_OnPacket -> sub_16FDF40 0x16FDF40; meaning unknown.
  kUnknownWvs177 = 177,
  // CWvsContext_OnPacket -> sub_16D84D0 0x16D84D0; meaning unknown.
  kUnknownWvs178 = 178,
  // CWvsContext::OnSetBuyEquipExt 0x1663530; KMST LP_SetBuyEquipExt.
  kSetBuyEquipExt = 179,
  // CWvsContext::OnSetPassenserRequest 0x16E16F0; KMST LP_SetPassenserRequest.
  kSetPassenserRequest = 180,
  // 0x1687940; KMST LP_ScriptProgressMessageBySoul (same handler).
  kScriptProgressMessageBySoul = 181,
  // 0x16879F0; KMST LP_ScriptProgressMessage (same handler).
  kScriptProgressMessage = 182,
  // 0x1687A90; KMST LP_ScriptProgressItemMessage (same handler).
  kScriptProgressItemMessage = 183,
  // CWvsContext::OnStaticScreenMessage 0x1687B40; named after its handler.
  kStaticScreenMessage = 184,
  // CWvsContext_OnPacket -> sub_165D120 0x165D120; meaning unknown.
  kUnknownWvs185 = 185,
  // CWvsContext_OnPacket -> sub_1687C00 0x1687C00; meaning unknown.
  kUnknownWvs186 = 186,
  // CWvsContext::OnProgressMessageFont 0x168F2A0; KMST LP_ProgressMessageFont.
  kProgressMessageFont = 187,
  // CWvsContext::OnDataCRCCheckFailed 0x1687D50; KMST LP_DataCRCCheckFailed.
  kDataCRCCheckFailed = 188,
  // CWvsContext_OnPacket -> sub_16BCC60 0x16BCC60; meaning unknown.
  kUnknownWvs189 = 189,
  // CWvsContext::OnShowSlotMessage 0x1687EB0; KMST LP_ShowSlotMessage.
  kShowSlotMessage = 190,
  // CWvsContext::OnWildHunterInfo 0x16DD8A0; KMST LP_WildHunterInfo.
  kWildHunterInfo = 191,
  // CWvsContext::OnZeroInfo 0x16EF8A0; KMST LP_ZeroInfo (same handler).
  kZeroInfo = 192,
  // CWvsContext::OnZeroWP 0x16D4440; KMST LP_ZeroWP (same handler).
  kZeroWP = 193,
  // CWvsContext::OnZeroInfoSubHP 0x16EF9D0; KMST LP_ZeroInfoSubHP.
  kZeroInfoSubHP = 194,
  // CWvsContext_OnPacket -> sub_1690120 0x1690120; meaning unknown.
  kUnknownWvs195 = 195,
  // CWvsContext_OnPacket -> sub_16BCD60 0x16BCD60; meaning unknown.
  kUnknownWvs196 = 196,
  // CWvsContext_OnPacket -> sub_167C210 0x167C210; meaning unknown.
  kUnknownWvs197 = 197,
  // CWvsContext_OnPacket -> sub_16FE0A0 0x16FE0A0; meaning unknown.
  kUnknownWvs198 = 198,
  // CWvsContext_OnPacket -> sub_16CD330 0x16CD330; meaning unknown.
  kUnknownWvs199 = 199,
  // CWvsContext_OnPacket -> sub_16BB5F0 0x16BB5F0; meaning unknown.
  kUnknownWvs200 = 200,
  // CWvsContext_OnPacket -> sub_165C090 0x165C090; meaning unknown.
  kUnknownWvs201 = 201,
  // CWvsContext::OnResultInstanceTable 0x1720430; KMST LP_ResultInstanceTable.
  kResultInstanceTable = 202,
  // CWvsContext::OnCoolTimeSet 0x16753C0; KMST LP_CoolTimeSet (same handler).
  kCoolTimeSet = 203,
  // CWvsContext::OnItemPotChange 0x1721EC0; KMST LP_ItemPotChange.
  kItemPotChange = 204,
  // CWvsContext::OnSetItemCoolTime 0x16754D0; v176 SET_ITEM_COOL_TIME (order).
  kSetItemCoolTime = 205,
  // CWvsContext::OnSetAdDisplayInfo 0x16CC930; KMST LP_SetAdDisplayInfo.
  kSetAdDisplayInfo = 206,
  // CWvsContext::OnSetAdDisplayStatus 0x16CE350; KMST LP_SetAdDisplayStatus.
  kSetAdDisplayStatus = 207,
  // 0x16E9F20; KMST LP_SetSonOfLinkedSkillResult (same handler).
  kSetSonOfLinkedSkillResult = 208,
  // CWvsContext::OnSetMapleStyleInfo 0x16CD1F0; v176 SET_MAPLE_STYLE_INFO.
  kSetMapleStyleInfo = 209,
  // CWvsContext::OnSetBuyLimitCount 0x1694360; KMST LP_SetBuyLimitCount.
  kSetBuyLimitCount = 210,
  // CWvsContext::OnResetBuyLimitCount 0x166EBC0; named after its handler.
  kResetBuyLimitCount = 211,
  // CWvsContext_OnPacket -> sub_1694520 0x1694520; meaning unknown.
  kUnknownWvs212 = 212,
  // 0x1675720; KMST LP_UpdateUIEventListInfo (same handler).
  kUpdateUIEventListInfo = 213,
  // CWvsContext::OnDojangRankingResult 0x1694750; named after its handler.
  kDojangRankingResult = 214,
  // CUIFieldItem::OnPacket 0xF80DC0; named after its handler.
  kUPacket = 215,
  // CUIFieldItemInventory::OnPacket 0xF81060; named after its handler.
  kUPacket216 = 216,
  // CWvsContext::OnShutdownMessage 0x16A8BB0; KMST LP_ShutdownMessage.
  kShutdownMessage = 217,
  // CWvsContext::OnResultSetStealSkill 0x16D3560; KMST LP_ResultSetStealSkill.
  kResultSetStealSkill = 218,
  // CWvsContext::OnSlashCommand 0x1700EE0; KMST LP_SlashCommand (same handler).
  kSlashCommand = 219,
  // CWvsContext::OnStartNavigation 0x16EC8D0; v176 START_NAVIGATION (order).
  kStartNavigation = 220,
  // CWvsContext::OnFunckeySetByScript 0x16DBDC0; v176 FUNCKEY_SET_BY_SCRIPT.
  kFunckeySetByScript = 221,
  // 0x16D66E0; KMST LP_CharacterPotentialSet (same handler).
  kCharacterPotentialSet = 222,
  // 0x16D6800; KMST LP_CharacterPotentialReset (same handler).
  kCharacterPotentialReset = 223,
  // CWvsContext::OnCharacterHonorExp 0x16D6900; KMST LP_CharacterHonorExp.
  kCharacterHonorExp = 224,
  // CUIAswanState::OnPacket 0xDCFE40; named after its handler.
  kUPacket225 = 225,
  // CWvsContext::OnAswanResult 0x16CE370; KMST LP_AswanResult (same handler).
  kAswanResult = 226,
  // CWvsContext::OnReadyForRespawn 0x1675780; KMST LP_ReadyForRespawn.
  kReadyForRespawn = 227,
  // 0x16782C0; KMST LP_ReadyForRespawnByPoint (same handler).
  kReadyForRespawnByPoint = 228,
  // 0x1684D80; KMST LP_OpenReadyForRespawnUI (same handler).
  kOpenReadyForRespawnUI = 229,
  // CWvsContext::OnCharacterHonorGift 0x16A9C80; KMST LP_CharacterHonorGift.
  kCharacterHonorGift = 230,
  // 0x16BB720; KMST LP_CrossHunterCompleteResult (same handler).
  kCrossHunterCompleteResult = 231,
  // 0x16BB810; KMST LP_CrossHunterShopResult (same handler).
  kCrossHunterShopResult = 232,
  // CWvsContext::OnSetCashItemNotice 0x16D6BA0; KMST LP_SetCashItemNotice.
  kSetCashItemNotice = 233,
  // CWvsContext::OnSetSpecialCashItem 0x16CC960; KMST LP_SetSpecialCashItem.
  kSetSpecialCashItem = 234,
  // CWvsContext::OnShowEventNotice 0x16CC970; KMST LP_ShowEventNotice.
  kShowEventNotice = 235,
  // CWvsContext::OnBoardGameResult 0x169EB70; KMST LP_BoardGameResult.
  kBoardGameResult = 236,
  // CWvsContext::OnYutGameResult 0x169EC90; KMST LP_YutGameResult.
  kYutGameResult = 237,
  // CWvsContext::OnValuePackResult 0x1675D60; KMST LP_ValuePackResult.
  kValuePackResult = 238,
  // CWvsContext::OnNaviFlyingResult 0x16FA2C0; v176 NAVI_FLYING_RESULT (order).
  kNaviFlyingResult = 239,
  // CWvsContext::SetExclRequestSent 0x166F4E0; v176 SET_EXCL_REQUEST_SENT.
  kSetExclRequestSent = 240,
  // OnCheckWeddingExResult 0x16EBAD0; v176 CHECK_WEDDING_EX_RESULT (order).
  kCheckWeddingExResult = 241,
  // CWvsContext::OnBingoResult 0x169EDB0; KMST LP_BingoResult (same handler).
  kBingoResult = 242,
  // 0x169EEA0; KMST LP_BingoCassandraResult (same handler).
  kBingoCassandraResult = 243,
  // CWvsContext::OnUpdateVIPGrade 0x16A96D0; KMST LP_UpdateVIPGrade.
  kUpdateVIPGrade = 244,
  // CWvsContext::OnMesoRangerResult 0x16A9710; KMST LP_MesoRangerResult.
  kMesoRangerResult = 245,
  // CWvsContext::OnSetMaplePoint 0x16A99B0; KMST LP_SetMaplePoint.
  kSetMaplePoint = 246,
  // ADDITIONALCASHINFO::Decode 0x165C140; named after its handler.
  kADecode = 247,
  // CWvsContext::OnSetMiracleTimeInfo 0x16EC8F0; named after its handler.
  kSetMiracleTimeInfo = 248,
  // 0x16D6CD0; KMST LP_HyperSkillResetResult (same handler).
  kHyperSkillResetResult = 249,
  // CWvsContext::OnGetServerTime 0x16FAB40; KMST LP_GetServerTime.
  kGetServerTime = 250,
  // 0x16FACA0; KMST LP_GetCharacterPosition (same handler).
  kGetCharacterPosition = 251,
  // CWvsContext::OnReturnEffectConfirm 0x1694990; KMST LP_ReturnEffectConfirm.
  kReturnEffectConfirm = 253,
  // 0x166EED0; KMST LP_ReturnEffectModified (same handler).
  kReturnEffectModified = 254,
  // CWvsContext::OnWhiteAddtionalCubeResult 0x16AA340; named after its handler.
  kWhiteAddtionalCubeResult = 255,
  // CWvsContext::OnMemorialCubeResult 0x16A9E50; KMST LP_MemorialCubeResult.
  kMemorialCubeResult = 256,
  // 0x166F130; KMST LP_MemorialCubeModified (same handler).
  kMemorialCubeModified = 257,
  // CWvsContext::OnDressUpInfoModified 0x16A99E0; KMST LP_DressUpInfoModified.
  kDressUpInfoModified = 258,
  // 0x16681C0; KMST LP_ResetOnStateForOnOffSkill (same handler).
  kResetOnStateForOnOffSkill = 259,
  // 0x1682420; KMST LP_SetOffStateForOnOffSkill (same handler).
  kSetOffStateForOnOffSkill = 260,
  // CWvsContext::OnIssueReloginCookie 0x1684F60; KMST LP_IssueReloginCookie.
  kIssueReloginCookie = 261,
  // CWvsContext::OnAvatarPackTest 0x16FA630; KMST LP_AvatarPackTest.
  kAvatarPackTest = 262,
  // CWvsContext::OnEvolvingResult 0x1706A30; KMST LP_EvolvingResult.
  kEvolvingResult = 263,
  // CWvsContext::OnActionBarResult 0x1676100; KMST LP_ActionBarResult.
  kActionBarResult = 264,
  // sub_165D470 0x165D470; KMST LP_GuildContentResult (order).
  kGuildContentResult = 265,
  // CWvsContext::OnGuildSearchResult 0x16AAEE0; KMST LP_GuildSearchResult.
  kGuildSearchResult = 266,
  // CUIButterFlyCustomize::OnPacket 0xE52590; named after its handler.
  kUPacket267 = 267,
  // 0x16BB610; KMST LP_HalloweenCandyRankingResult (same handler).
  kHalloweenCandyRankingResult = 268,
  // CWvsContext::OnGetRewardResult 0x16FBB90; KMST LP_GetRewardResult.
  kGetRewardResult = 269,
  // CWvsContext::OnMentoring 0x16ED690; KMST LP_Mentoring (same handler).
  kMentoring = 270,
  // CWvsContext::OnGetLotteryResult 0x16E2D20; KMST LP_GetLotteryResult.
  kGetLotteryResult = 271,
  // CWvsContext::OnCheckProcessResult 0x16E2DC0; v176 CHECK_PROCESS_RESULT.
  kCheckProcessResult = 272,
  // 0x165D450; KMST LP_CompleteNpcSpeechSuccess (same handler).
  kCompleteNpcSpeechSuccess = 273,
  // CWvsContext_OnPacket -> sub_167B070 0x167B070; meaning unknown.
  kUnknownWvs274 = 274,
  // CWvsContext_OnPacket -> sub_16EC940 0x16EC940; meaning unknown.
  kUnknownWvs275 = 275,
  // CWvsContext::OnAvatarMegaphoneRes 0x16E3570; KMST LP_AvatarMegaphoneRes.
  kAvatarMegaphoneRes = 276,
  // CWvsContext::OnSetAvatarMegaphone 0x16E3690; v176 SET_AVATAR_MEGAPHONE.
  kSetAvatarMegaphone = 277,
  // CWvsContext::OnClearAvatarMegaphone 0x16CD2C0; v176 CLEAR_AVATAR_MEGAPHONE.
  kClearAvatarMegaphone = 278,
  // CWvsContext::OnRequestEventList 0x1694F60; KMST LP_RequestEventList.
  kRequestEventList = 279,
  // CWvsContext::OnLikePoint 0x16D77D0; KMST LP_LikePoint (same handler).
  kLikePoint = 280,
  // CWvsContext::OnSignErrorAck 0x16AABC0; KMST LP_SignErrorAck (same handler).
  kSignErrorAck = 281,
  // CWvsContext::OnAskAfterErrorAck 0x16AAD70; KMST LP_AskAfterErrorAck.
  kAskAfterErrorAck = 282,
  // CWvsContext::OnEventNameTag 0x168BDA0; v176 EVENT_NAME_TAG (order).
  kEventNameTag = 283,
  // CWvsContext::OnAcquireEventNameTag 0x16638B0; v176 ACQUIRE_EVENT_NAME_TAG.
  kAcquireEventNameTag = 284,
  // CWvsContext::OnJobFreeChangeResult 0x16AB190; KMST LP_JobFreeChangeResult.
  kJobFreeChangeResult = 285,
  // CWvsContext::OnEventLotteryOpen 0x16DDB10; KMST LP_EventLotteryOpen.
  kEventLotteryOpen = 286,
  // CWvsContext::OnEventLotteryResult 0x16CD2F0; KMST LP_EventLotteryResult.
  kEventLotteryResult = 287,
  // OnInvasionSupportStateChange 0x8FFB60; v176 INVASION_SUPPORT_STATE (order).
  kInvasionSupportState = 288,
  // 0x900100; KMST LP_InvasionSupportAttackResult (same handler).
  kInvasionSupportAttackResult = 289,
  // CInvasionSupportMan::OnBossKillResult 0x900310; named after its handler.
  kInvasionBossKillResult = 290,
  // 0x8FD420; v176 INVASION_SUPPORT_SETTING_REFRESH (order).
  kInvasionSupportSettingRefresh = 291,
  // OnInvasionElapsedTime 0x8FD500; KMST LP_InvasionElapsedTime (same handler).
  kInvasionElapsedTime = 292,
  // OnInvasionSystemMsg 0x900840; KMST LP_InvasionSystemMsg (same handler).
  kInvasionSystemMsg = 293,
  // CWvsContext::OnScreenMsg 0x1694900; KMST LP_ScreenMsg (same handler).
  kScreenMsg = 295,
  // sub_16E5350 0x16E5350; v176 LIMIT_GOODS_NOTICE_RESULT (order).
  kLimitGoodsNoticeResult = 296,
  // 0x1714250; v176 MONSTER_BATTLE_SYSTEM_RESULT (order).
  kMonsterBattleSystemResult = 298,
  // 0x1715730; v176 MONSTER_BATTLE_COMBAT_RESULT (order).
  kMonsterBattleCombatResult = 299,
  // 0x169F3E0; KMST LP_UniverseBossImpossible (same handler).
  kUniverseBossImpossible = 301,
  // CWvsContext::OnCashShopPreviewInfo 0x167B1E0; KMST LP_CashShopPreviewInfo.
  kCashShopPreviewInfo = 302,
  // 0x167B730; KMST LP_ChangeSoulCollectionResult (same handler).
  kChangeSoulCollectionResult = 303,
  // 0x1676590; KMST LP_SelectSoulCollectionResult (same handler).
  kSelectSoulCollectionResult = 304,
  // CWvsContext::OnMasterPieceReward 0x16EE250; v176 MASTER_PIECE_REWARD.
  kMasterPieceReward = 305,
  // 0x16D3460; KMST LP_PendantSlotIncResult (same handler).
  kPendantSlotIncResult = 306,
  // OnBossArenaMatchSuccess 0x16FDD90; v176 BOSS_ARENA_MATCH_SUCCESS (order).
  kBossArenaMatchSuccess = 307,
  // CWvsContext::OnBossArenaMatchFail 0x16D8280; KMST LP_BossArenaMatchFail.
  kBossArenaMatchFail = 308,
  // 0x16FDE20; KMST LP_BossArenaMatchRequestDone (same handler).
  kBossArenaMatchRequestDone = 309,
  // CWvsContext::OnUserSoulMatching 0x167B8C0; KMST LP_UserSoulMatching.
  kUserSoulMatching = 310,
  // OnCatapultUpgradeSkill 0x1663930; KMST LP_Catapult_UpgradeSkill (order).
  kCatapult_UpgradeSkill = 311,
  // CWvsContext::OnCatapultResetSkill 0x1663980; KMST LP_Catapult_ResetSkill.
  kCatapult_ResetSkill = 312,
  // 0x16CF640; KMST LP_PartyQuestRankingResult (same handler).
  kPartyQuestRankingResult = 313,
  // 0x16CE310; v176 SET_COORDINATION_CONTEST_INFO (order).
  kSetCoordinationContestInfo = 314,
  // CWvsContext::OnWorldTransferResult 0x1729A50; KMST LP_WorldTransferResult.
  kWorldTransferResult = 315,
  // CWvsContext::OnTrunkSlotIncResult 0x16D9990; named after its handler.
  kTrunkSlotIncResult = 316,
  // CWvsContext::OnEliteMobWMI 0x16AF170; named after its handler.
  kEliteMobWMI = 317,
  // OnNotifyWorldTransferHelper 0x17299B0; named after its handler.
  kNotifyWorldTransferHelper = 318,
  // CWvsContext_OnEquipmentEnchant 0x165D4E0; named after its handler.
  kEquipmentEnchant = 319,
  // CWvsContext::OnTopTowerRankResult 0x167BAE0; KMST LP_TopTowerRankResult.
  kTopTowerRankResult = 320,
  // 0x167BC60; KMST LP_FriendTowerRankResult (same handler).
  kFriendTowerRankResult = 321,
  // CWvsContext::OnTowerResultUIOpen 0x16639B0; KMST LP_TowerResultUIOpen.
  kTowerResultUIOpen = 322,
  // CWvsContext::OnMannequinResult 0x1682710; KMST LP_MannequinResult.
  kMannequinResult = 323,
  // CWvsContext::OnIronBoxPacket 0x16CE530; named after its handler.
  kIronBoxPacket = 324,
  // 0x1676600; KMST LP_CreateKoreanJumpingGame (same handler).
  kCreateKoreanJumpingGame = 325,
  // CWvsContext::OnCreateSwingGame 0x16766C0; KMST LP_CreateSwingGame.
  kCreateSwingGame = 326,
  // OnUpdateMapleTVShowTime 0x1663A80; v176 UPDATE_MAPLE_TV_SHOW_TIME (order).
  kUpdateMapleTvShowTime = 327,
  // CWvsContext::OnReturnToTitle 0x16CCA40; KMST LP_ReturnToTitle.
  kReturnToTitle = 328,
  // 0x1663B30; KMST LP_FlameWizardFlameWalkEffect (same handler).
  kFlameWizardFlameWalkEffect = 329,
  // 0x1668460; KMST LP_FlameWizardFlareBlink (same handler).
  kFlameWizardFlareBlink = 330,
  // CWvsContext::OnSummonedAvatarSync 0x1663C70; KMST LP_SummonedAvatarSync.
  kSummonedAvatarSync = 331,
  // CWvsContext::OnCashShopEventInfo 0x1694FA0; KMST LP_CashShopEventInfo.
  kCashShopEventInfo = 332,
  // CWvsContext::OnBlackList 0x16AF610; KMST LP_BlackList (same handler).
  kBlackList = 333,
  // CWvsContext::OnOpenUITest 0x16684A0; v176 OPEN_UI_TEST (order).
  kOpenUiTest = 334,
  // CWvsContext_OnSwitchBlackListView 0x165C290; v176 SWITCH_BLACK_LIST_VIEW.
  kSwitchBlackListView = 335,
  // 0x167BFC0; KMST LP_ScrollUpgradeFeverTime (same handler).
  kScrollUpgradeFeverTime = 336,
  // CWvsContext::OnTextEquipInfo 0x168F5E0; KMST LP_TextEquipInfo.
  kTextEquipInfo = 337,
  // CWvsContext::OnTextEquipUIOpen 0x169F460; KMST LP_TextEquipUIOpen.
  kTextEquipUIOpen = 338,
  // 0x166F660; KMST LP_UIStarPlanetMiniGameResult (same handler).
  kUIStarPlanetMiniGameResult = 339,
  // 0x16AF850; KMST LP_UIStarPlanetTrendShop (same handler).
  kUIStarPlanetTrendShop = 340,
  // 0x168F500; v176 UI_STAR_PLANET_MINI_GAME_QUEUE (order).
  kUiStarPlanetMiniGameQueue = 341,
  // sub_16684D0 0x16684D0; v176 STAR_PLANET_ROUND_INFO (order).
  kStarPlanetRoundInfo = 343,
  // CWvsContext::OnStarPlanetResult 0x16A0160; KMST LP_StarPlanetResult.
  kStarPlanetResult = 344,
  // CWvsContext::OnBackSpeedCtrl 0x1663D40; KMST LP_BackSpeedCtrl.
  kBackSpeedCtrl = 345,
  // CWvsContext::OnSetMazeArea 0x16E5440; KMST LP_SetMazeArea (same handler).
  kSetMazeArea = 346,
  // CWvsContext_OnCommerciResult 0x16BBBD0; named after its handler.
  kCommerciResult = 347,
  // CWvsContext_OnPacket -> sub_1713F50 0x1713F50; meaning unknown.
  kUnknownWvs348 = 348,
  // CWvsContext_OnPacket -> sub_1710EB0 0x1710EB0; meaning unknown.
  kUnknownWvs349 = 349,
  // CWvsContext_OnPacket -> sub_17125D0 0x17125D0; meaning unknown.
  kUnknownWvs350 = 350,
  // CWvsContext_OnPacket -> sub_16D8400 0x16D8400; meaning unknown.
  kUnknownWvs351 = 351,
  // CWvsContext_OnMagicWheelResult 0x1676BC0; named after its handler.
  kMagicWheelResult = 352,
  // CWvsContext_OnRewardResult 0x16EE3B0; named after its handler.
  kRewardResult = 353,
  // CWvsContext_OnPacket -> sub_16CE820 0x16CE820; meaning unknown.
  kUnknownWvs354 = 354,
  // CWvsContext_OnPacket -> sub_16E7480 0x16E7480; meaning unknown.
  kUnknownWvs355 = 355,
  // CWvsContext_OnPacket -> sub_784C30 0x784C30; meaning unknown.
  kUnknownWvs356 = 356,
  // CWvsContext_OnPacket -> sub_1677350 0x1677350; meaning unknown.
  kUnknownWvs357 = 357,
  // CWvsContext_OnPacket -> sub_1677410 0x1677410; meaning unknown.
  kUnknownWvs358 = 358,
  // CWvsContext_OnPacket -> sub_16E76E0 0x16E76E0; meaning unknown.
  kUnknownWvs359 = 359,
  // CWvsContext_OnPacket -> sub_16EFCA0 0x16EFCA0; meaning unknown.
  kUnknownWvs360 = 360,
  // CWvsContext::OnMacroSysDataInit 0x16CD0A0; KMST LP_MacroSysDataInit.
  kMacroSysDataInit = 361,
  // CStage::OnPacket 0xCF8720 -> CStage::OnSetField 0xCF6240.
  kSetField = 362,
  // CStage::OnSetMonsterFarm 0xCF8340; v176 SET_FARM_FIELD (order).
  kSetFarmField = 363,
  // CStage_OnSetITC 0xCF8550; v176 SET_AUCTION_HOUSE_FIELD (order).
  kSetAuctionHouseField = 364,
  // CStage::OnSetCashShop 0xCF8110; KMST LP_SetCashShop (same handler).
  kSetCashShop = 365,
  // CMapLoadable::OnPacket -> sub_A46640 0xA46640; meaning unknown.
  kUnknownMap366 = 366,
  // CMapLoadable::OnPacket -> sub_A519E0 0xA519E0; meaning unknown.
  kUnknownMap367 = 367,
  // CMapLoadable::OnPacket -> sub_A51A90 0xA51A90; meaning unknown.
  kUnknownMap368 = 368,
  // CMapLoadable::OnPacket -> sub_A52220 0xA52220; meaning unknown.
  kUnknownMap369 = 369,
  // CMapLoadable::OnPacket -> sub_A5B890 0xA5B890; meaning unknown.
  kUnknownMap370 = 370,
  // CField::OnPacket -> sub_7AD890 0x7AD890; meaning unknown.
  kUnknownField371 = 371,
  // CField::OnPacket -> sub_7ADC80 0x7ADC80; meaning unknown.
  kUnknownField372 = 372,
  // CField::OnPacket -> sub_7AE040 0x7AE040; meaning unknown.
  kUnknownField373 = 373,
  // CField::OnPacket -> sub_782560 0x782560; meaning unknown.
  kUnknownField374 = 374,
  // CField::OnPacket -> sub_7B2080 0x7B2080; meaning unknown.
  kUnknownField375 = 375,
  // CField::OnPacket -> sub_79DBB0 0x79DBB0; meaning unknown.
  kUnknownField376 = 376,
  // CField::OnPacket -> sub_7B2450 0x7B2450; meaning unknown.
  kUnknownField377 = 377,
  // CField::OnPacket -> sub_7B10E0 0x7B10E0; meaning unknown.
  kUnknownField378 = 378,
  // CField::OnPacket -> sub_7900A0 0x7900A0; meaning unknown.
  kUnknownField379 = 379,
  // CField::OnPacket -> sub_7B82D0 0x7B82D0; meaning unknown.
  kUnknownField380 = 380,
  // CField::OnPacket -> sub_79DD00 0x79DD00; meaning unknown.
  kUnknownField381 = 381,
  // CField::OnPacket -> sub_79DD80 0x79DD80; meaning unknown.
  kUnknownField382 = 382,
  // CField::OnPacket -> sub_788090 0x788090; meaning unknown.
  kUnknownField383 = 383,
  // CField::OnPacket -> sub_7B7510 0x7B7510; meaning unknown.
  kUnknownField384 = 384,
  // CField::OnPacket -> sub_7AF2E0 0x7AF2E0; meaning unknown.
  kUnknownField385 = 385,
  // CField::OnPacket -> sub_7AF410 0x7AF410; meaning unknown.
  kUnknownField386 = 386,
  // CField::OnPacket -> CField::OnQuiz 0x796AF0; KMST LP_Quiz (same handler).
  kQuiz = 387,
  // CField::OnPacket -> CField::OnDesc 0x7971F0; KMST LP_Desc (same handler).
  kDesc = 388,
  // CField::OnPacket -> inline case; v176 CLOCK (order).
  kClock = 389,
  // CField::OnPacket -> sub_78B1E0 0x78B1E0; v176 SET_QUEST_CLEAR (order).
  kSetQuestClear = 392,
  // CField::OnSetQuestTime 0x788510; KMST LP_SetQuestTime (same handler).
  kSetQuestTime = 393,
  // CField::OnPacket -> sub_7A0040 0x7A0040; meaning unknown.
  kUnknownField394 = 394,
  // CField::OnSetObjectState 0x79F5E0; KMST LP_SetObjectState (same handler).
  kSetObjectState = 395,
  // CField::OnPacket -> sub_782540 0x782540; meaning unknown.
  kUnknownField396 = 396,
  // CField::OnStalkResult 0x79F660; KMST LP_StalkResult (same handler).
  kStalkResult = 398,
  // sub_80DB60 -> sub_80D920 0x80D920; meaning unknown.
  kUnknown399 = 399,
  // sub_811D70 -> inline case; meaning unknown.
  kUnknown400 = 400,
  // CField::OnPacket -> sub_C13FB0 0xC13FB0; meaning unknown.
  kUnknownField401 = 401,
  // CField::OnPacket -> sub_79F760 0x79F760; meaning unknown.
  kUnknownField402 = 402,
  // CField::OnPacket -> sub_790480 0x790480; meaning unknown.
  kUnknownField403 = 403,
  // CField::OnSmartMobNotice 0x7B9D90; named after its handler.
  kSmartMobNotice = 405,
  // CField::OnChangePhase 0x796870; named after its handler.
  kChangePhase = 406,
  // CField::OnChangeMobZone 0x78B180; named after its handler.
  kChangeMobZone = 407,
  // sub_7FF240 -> inline case; meaning unknown.
  kUnknown408 = 408,
  // CField::OnPacket -> sub_7828A0 0x7828A0; meaning unknown.
  kUnknownField409 = 409,
  // OnCurNodeEventEnd 0x8F8C90; named after its handler.
  kInCurNodeEventEnd = 410,
  // CField::OnCreateForceAtom 0x7B4520; named after its handler.
  kCreateForceAtom = 411,
  // CField::OnPacket -> sub_78E650 0x78E650; meaning unknown.
  kUnknownField412 = 412,
  // CField::OnSetQuickMoveInfo 0x7A8B10; KMST LP_SetQuickMoveInfo.
  kSetQuickMoveInfo = 413,
  // CField::OnPacket -> sub_790C30 0x790C30; meaning unknown.
  kUnknownField414 = 414,
  // CField::OnPacket -> sub_7F8A30 0x7F8A30; meaning unknown.
  kUnknownField415 = 415,
  // CField::OnPacket -> sub_7F6B70 0x7F6B70; meaning unknown.
  kUnknownField416 = 416,
  // CField::OnB2FootHoldCreate 0x7B3F70; named after its handler.
  kB2FootHoldCreate = 417,
  // CField::OnPacket -> sub_7E6820 0x7E6820; meaning unknown.
  kUnknownField418 = 418,
  // CField::OnPacket -> sub_7E6540 0x7E6540; meaning unknown.
  kUnknownField419 = 419,
  // CField::OnPacket -> sub_7E6F10 0x7E6F10; meaning unknown.
  kUnknownField420 = 420,
  // CField::OnPacket -> sub_7ECA60 0x7ECA60; meaning unknown.
  kUnknownField421 = 421,
  // CField::OnPacket -> sub_78BEA0 0x78BEA0; meaning unknown.
  kUnknownField422 = 422,
  // CField::OnSetMirrorDungeonInfo 0x7A8CD0; KMST LP_SetMirrorDungeonInfo.
  kSetMirrorDungeonInfo = 425,
  // CField::OnPacket -> sub_782850 0x782850; meaning unknown.
  kUnknownField426 = 426,
  // CField::OnPacket -> CField::OnCannotDrop 0x798C80; named after its handler.
  kCannotDrop = 427,
  // CField::OnPacket -> sub_78E840 0x78E840; meaning unknown.
  kUnknownField428 = 428,
  // CField::OnPacket -> sub_788810 0x788810; meaning unknown.
  kUnknownField429 = 429,
  // CField::OnPacket -> sub_788790 0x788790; meaning unknown.
  kUnknownField430 = 430,
  // CField::OnPacket -> sub_7887D0 0x7887D0; meaning unknown.
  kUnknownField431 = 431,
  // CUICoordinationContest::OnPacket 0xE3D9C0; named after its handler.
  kUPacket432 = 432,
  // CField::OnEliteState 0x7A8E60; KMST LP_EliteState (same handler).
  kEliteState = 433,
  // CField::OnPlaySound 0x7A5910; KMST LP_PlaySound (same handler).
  kPlaySound = 434,
  // CField::OnStackEventGauge 0x790E40; KMST LP_StackEventGauge (same handler).
  kStackEventGauge = 435,
  // CField::OnPacket -> sub_7888B0 0x7888B0; meaning unknown.
  kUnknownField436 = 436,
  // CField::OnPacket -> sub_788AD0 0x788AD0; meaning unknown.
  kUnknownField437 = 437,
  // CUserPool::OnUserEnterField 0x155F9A0; KMST LP_UserEnterField.
  kUserEnterField = 438,
  // CUserPool::OnUserLeaveField 0x155DDD0; KMST LP_UserLeaveField.
  kUserLeaveField = 439,
  // CUserPool::OnUserCommonPacket -> sub_145FB80 0x145FB80; meaning unknown.
  kUnknownUser440 = 440,
  // CUserPool::OnUserCommonPacket -> sub_145FB80 0x145FB80; meaning unknown.
  kUnknownUser441 = 441,
  // CUser::OnADBoard 0x1433F50; KMST LP_UserADBoard (same handler).
  kUserADBoard = 442,
  // CUser::OnMiniRoomBalloon 0x1434180; KMST LP_UserMiniRoomBalloon.
  kUserMiniRoomBalloon = 443,
  // CUser::SetConsumeItemEffect 0x1448B10; named after its handler.
  kUserSetConsumeItemEffect = 444,
  // CUser::ShowItemUpgradeEffect 0x145F680; named after its handler.
  kUserShowItemUpgradeEffect = 445,
  // CUser::ShowItemSkillSocketUpgradeEffect 0x145E2E0; named after its handler.
  kUserShowItemSkillSocketUpgradeEffect = 447,
  // CUser::ShowItemSkillOptionUpgradeEffect 0x145E570; named after its handler.
  kUserShowItemSkillOptionUpgradeEffect = 448,
  // CUser::ShowItemReleaseEffect 0x145E860; named after its handler.
  kUserShowItemReleaseEffect = 449,
  // CUser::ShowItemUnreleaseEffect 0x145F030; named after its handler.
  kUserShowItemUnreleaseEffect = 450,
  // CUser::ShowItemLuckyItemEffect 0x145EC60; named after its handler.
  kUserShowItemLuckyItemEffect = 451,
  // CUserPool::OnUserCommonPacket -> sub_145F3D0 0x145F3D0; meaning unknown.
  kUnknownUser452 = 452,
  // CUserPool::OnUserCommonPacket -> sub_1461F40 0x1461F40; meaning unknown.
  kUnknownUser453 = 453,
  // CUserPool::OnUserCommonPacket -> sub_1462200 0x1462200; meaning unknown.
  kUnknownUser454 = 454,
  // CUser::ShowItemFireWorksEffect 0x145EA30; named after its handler.
  kUserShowItemFireWorksEffect = 455,
  // CUserPool::OnUserCommonPacket -> sub_1461960 0x1461960; meaning unknown.
  kUnknownUser456 = 456,
  // CUser::OnRedCubeResult 0x1416290; named after its handler.
  kUserRedCubeResult = 457,
  // CUserPool::OnUserCommonPacket -> sub_145F9F0 0x145F9F0; meaning unknown.
  kUnknownUser458 = 458,
  // CUserPool::OnUserCommonPacket -> sub_1412CF0 0x1412CF0; meaning unknown.
  kUnknownUser459 = 459,
  // CUserPool::OnUserCommonPacket -> sub_1412D30 0x1412D30; meaning unknown.
  kUnknownUser460 = 460,
  // CUserPool::OnUserCommonPacket -> sub_146A9F0 0x146A9F0; meaning unknown.
  kUnknownUser461 = 461,
  // CUser::OnDotByUser 0x1460E40; KMST LP_UserDotByUser (same handler).
  kUserDotByUser = 462,
  // sub_14179C0 0x14179C0; KMST LP_UserResetAllDot (order).
  kUserResetAllDot = 463,
  // CUser::OnDamageByUser 0x141CC50; KMST LP_UserDamageByUser (same handler).
  kUserDamageByUser = 464,
  // CUser::OnTeslaTriangle 0x143DA00; KMST LP_UserTeslaTriangle (same handler).
  kUserTeslaTriangle = 465,
  // CUserPool::OnUserCommonPacket -> sub_14188F0 0x14188F0; meaning unknown.
  kUnknownUser466 = 466,
  // CUserPool::OnUserCommonPacket -> sub_1416410 0x1416410; meaning unknown.
  kUnknownUser467 = 467,
  // CUserPool::OnUserCommonPacket -> sub_141C6D0 0x141C6D0; meaning unknown.
  kUnknownUser468 = 468,
  // CUserPool::OnUserCommonPacket -> sub_1412E10 0x1412E10; meaning unknown.
  kUnknownUser469 = 469,
  // CUserPool::OnUserCommonPacket -> sub_141F2B0 0x141F2B0; meaning unknown.
  kUnknownUser470 = 470,
  // CUserPool::OnUserCommonPacket -> inline case; meaning unknown.
  kUnknownUser471 = 471,
  // CUserPool::OnUserCommonPacket -> sub_141A050 0x141A050; meaning unknown.
  kUnknownUser472 = 472,
  // CUser::OnUserExplode 0x142CE10; KMST LP_UserExplode (same handler).
  kUserExplode = 473,
  // CUser::OnUserHitByCounter 0x141CCA0; KMST LP_UserHitByCounter.
  kUserHitByCounter = 474,
  // CUser::OnPyramidLethalAttack 0x1459160; KMST LP_PyramidLethalAttack.
  kPyramidLethalAttack = 475,
  // CUser::OnMixerResult 0x1419F00; KMST LP_UserMixerResult (same handler).
  kUserMixerResult = 476,
  // CUserPool::OnUserCommonPacket -> sub_1462470 0x1462470; meaning unknown.
  kUnknownUser477 = 477,
  // CUserPool::OnUserCommonPacket -> sub_1444830 0x1444830; meaning unknown.
  kUnknownUser478 = 478,
  // CUserPool::OnUserCommonPacket -> sub_1559230 0x1559230; meaning unknown.
  kUnknownUser479 = 479,
  // CUserPool::OnUserCommonPacket -> sub_1413220 0x1413220; meaning unknown.
  kUnknownUser480 = 480,
  // CUserPool::OnUserCommonPacket -> sub_1411120 0x1411120; meaning unknown.
  kUnknownUser481 = 481,
  // CUser::OnStarPlanetPointInfo 0x1444A00; KMST LP_UserStarPlanetPointInfo.
  kUserStarPlanetPointInfo = 482,
  // 0x1470FE0; KMST LP_UserStarPlanetAvatarLookSet (same handler).
  kUserStarPlanetAvatarLookSet = 483,
  // CUser::OnTossedByMobSkill 0x14182A0; named after its handler.
  kUserTossedByMobSkill = 484,
  // CUserPool::OnUserCommonPacket -> sub_1410930 0x1410930; meaning unknown.
  kUnknownUser485 = 485,
  // CField::OnPacket -> inline case; meaning unknown.
  kUnknownField486 = 486,
  // CUserPool::OnUserCommonPacket -> sub_141E330 0x141E330; meaning unknown.
  kUnknownUser487 = 487,
  // sub_1412EA0 -> sub_BC1640 0xBC1640; meaning unknown.
  kUnknown491 = 491,
  // sub_1412EA0 -> sub_BC7B10 0xBC7B10; meaning unknown.
  kUnknown492 = 492,
  // sub_1412EA0 -> sub_BC8410 0xBC8410; meaning unknown.
  kUnknown493 = 493,
  // sub_1412EA0 -> sub_BC3F70 0xBC3F70; meaning unknown.
  kUnknown494 = 494,
  // sub_1412EA0 -> sub_BC2710 0xBC2710; meaning unknown.
  kUnknown495 = 495,
  // CPet::OnHueChanged 0xBC1C70; KMST LP_PetHueChanged (same handler).
  kPetHueChanged = 496,
  // CPet::OnModified 0xBC8830; KMST LP_PetModified (same handler).
  kPetModified = 497,
  // sub_1412EA0 -> sub_BC7BD0 0xBC7BD0; meaning unknown.
  kUnknown498 = 498,
  // CUser::OnAndroidPacket -> sub_4CA9B0 0x4CA9B0; meaning unknown.
  kUnknownUser503 = 503,
  // CUser::OnAndroidPacket -> inline case; meaning unknown.
  kUnknownUser504 = 504,
  // CUser::OnAndroidPacket -> inline case; meaning unknown.
  kUnknownUser505 = 505,
  // CUser::OnFoxManPacket -> sub_8B0320 0x8B0320; meaning unknown.
  kUnknownUser508 = 508,
  // CUser::OnFoxManPacket -> sub_8B0340 0x8B0340; meaning unknown.
  kUnknownUser509 = 509,
  // CUser::OnFoxManPacket -> sub_8B4EB0 0x8B4EB0; meaning unknown.
  kUnknownUser510 = 510,
  // CUser::OnFoxManPacket -> sub_8B68F0 0x8B68F0; meaning unknown.
  kUnknownUser511 = 511,
  // sub_14185A0 -> sub_738400 0x738400; meaning unknown.
  kUnknown514 = 514,
  // sub_14185A0 -> sub_73D680 0x73D680; meaning unknown.
  kUnknown515 = 515,
  // sub_14185A0 -> sub_73D950 0x73D950; meaning unknown.
  kUnknown516 = 516,
  // sub_14185A0 -> sub_73D5E0 0x73D5E0; meaning unknown.
  kUnknown517 = 517,
  // CUser::OnSkillPetPacket -> inline case; meaning unknown.
  kUnknownUser521 = 521,
  // CUser::OnSkillPetPacket -> sub_60BE00 0x60BE00; meaning unknown.
  kUnknownUser522 = 522,
  // CUser::OnSkillPetPacket -> inline case; meaning unknown.
  kUnknownUser523 = 523,
  // CUserPool::OnUserRemotePacket -> sub_1557FD0 0x1557FD0; meaning unknown.
  kUnknownUser529 = 529,
  // CUserPool::OnUserRemotePacket -> nullsub_37 0x1567590; meaning unknown.
  kUnknownUser530 = 530,
  // sub_1577640 -> sub_C707A0 0xC707A0; meaning unknown.
  kUnknown531 = 531,
  // CUserRemote::OnShootAttack 0x1569E20; KMST LP_UserShootAttack.
  kUserShootAttack = 532,
  // sub_1577640 -> sub_156E7C0 0x156E7C0; KMST LP_UserMagicAttack (order).
  kUserMagicAttack = 533,
  // sub_1577640 -> sub_1570280 0x1570280; KMST LP_UserBodyAttack (order).
  kUserBodyAttack = 534,
  // sub_1569740 0x1569740; KMST LP_UserSkillPrepare (order).
  kUserSkillPrepare = 535,
  // sub_1569AA0 0x1569AA0; KMST LP_UserMovingShootAttackPrepare (order).
  kUserMovingShootAttackPrepare = 536,
  // sub_1569C20 0x1569C20; KMST LP_UserSkillCancel (order).
  kUserSkillCancel = 537,
  // CUserRemote::OnHit 0x1578FA0; KMST LP_UserHit (same handler).
  kUserHit = 538,
  // CUser::OnEmotion 0x1419950; KMST LP_UserEmotion (same handler).
  kUserEmotion = 539,
  // CUser::OnAndroidEmotion 0x14199A0; KMST LP_AndroidEmotion (same handler).
  kAndroidEmotion = 540,
  // 0x1559310; KMST LP_UserSetActiveEffectItem (same handler).
  kUserSetActiveEffectItem = 541,
  // CUserRemote::OnSetMonkeyEffectItem 0x1559330; named after its handler.
  kUserSetMonkeyEffectItem = 542,
  // CUserRemote::OnSetActiveNickItem 0x1559350; KMST LP_UserSetActiveNickItem.
  kUserSetActiveNickItem = 543,
  // 0x1559370; KMST LP_UserSetDefaultWingItem (same handler).
  kUserSetDefaultWingItem = 544,
  // 0x1559390; KMST LP_UserSetKaiserTransformItem (same handler).
  kUserSetKaiserTransformItem = 545,
  // sub_1568780 0x1568780; KMST LP_UserSetCustomRiding (order).
  kUserSetCustomRiding = 546,
  // 0x1567EC0; KMST LP_UserShowUpgradeTombEffect (same handler).
  kUserShowUpgradeTombEffect = 547,
  // sub_1572C40 0x1572C40; KMST LP_UserSetActivePortableChair (order).
  kUserSetActivePortableChair = 548,
  // sub_15689A0 0x15689A0; KMST LP_UserAvatarModified (order).
  kUserAvatarModified = 549,
  // CUser::OnEffect 0x14659E0; named after its handler.
  kUserEffect = 550,
  // sub_1568E20 0x1568E20; KMST LP_UserTemporaryStatSet (order).
  kUserTemporaryStatSet = 551,
  // sub_1568320 0x1568320; KMST LP_UserTemporaryStatReset (order).
  kUserTemporaryStatReset = 552,
  // CUserRemote::OnReceiveHP 0x1567CD0; named after its handler.
  kUserReceiveHP = 553,
  // sub_1572BC0 0x1572BC0; KMST LP_UserGuildNameChanged (order).
  kUserGuildNameChanged = 554,
  // CUserRemote::OnGuildMarkChanged 0x1567E50; KMST LP_UserGuildMarkChanged.
  kUserGuildMarkChanged = 555,
  // sub_1567EA0 0x1567EA0; KMST LP_UserPvPTeamChanged (order).
  kUserPvPTeamChanged = 556,
  // CUserRemote::OnGatherActionSet 0x1570B30; KMST LP_GatherActionSet.
  kGatherActionSet = 557,
  // CUserRemote::OnUpdatePvPHPTag 0x1567D40; KMST LP_UpdatePvPHPTag.
  kUpdatePvPHPTag = 558,
  // CUserRemote::OnDragonGlide 0x1568EB0; named after its handler.
  kUserDragonGlide = 559,
  // sub_1568910 0x1568910; KMST LP_UserKeyDownAreaMove (order).
  kUserKeyDownAreaMove = 560,
  // CUserRemote::OnLaserInfoForRemote 0x1567FA0; named after its handler.
  kUserLaserInfoForRemote = 561,
  // sub_15713F0 0x15713F0; KMST LP_UserKaiserColorOrMorphChange (order).
  kUserKaiserColorOrMorphChange = 562,
  // CUserRemote::OnDestroyGrenade 0x15685B0; named after its handler.
  kUserDestroyGrenade = 563,
  // CUser::OnSetItemAction 0x1458890; KMST LP_UserSetItemAction (same handler).
  kUserSetItemAction = 564,
  // sub_15693D0 0x15693D0; KMST LP_ZeroTag (order).
  kZeroTag = 565,
  // sub_1567A70 0x1567A70; KMST LP_UserIntrusionEffect (order).
  kUserIntrusionEffect = 566,
  // sub_1567A90 0x1567A90; KMST LP_ZeroLastAssistState (order).
  kZeroLastAssistState = 567,
  // CUserRemote::OnSetMoveGrenade 0x15685F0; KMST LP_UserSetMoveGrenade.
  kUserSetMoveGrenade = 568,
  // CUserPool::OnUserRemotePacket -> sub_1572D30 0x1572D30; meaning unknown.
  kUnknownUser569 = 569,
  // CUserPool::OnUserRemotePacket -> sub_1570E70 0x1570E70; meaning unknown.
  kUnknownUser570 = 570,
  // CUserPool::OnUserRemotePacket -> sub_1567AB0 0x1567AB0; meaning unknown.
  kUnknownUser571 = 571,
  // CUserPool::OnUserRemotePacket -> sub_14303E0 0x14303E0; meaning unknown.
  kUnknownUser572 = 572,
  // CUserPool::OnUserRemotePacket -> sub_14635A0 0x14635A0; meaning unknown.
  kUnknownUser574 = 574,
  // CUserRemote::OnThrowGrenade 0x15684D0; KMST LP_UserThrowGrenade.
  kUserThrowGrenade = 575,
  // CUser::OnEmotion 0x1419950; named after its handler.
  kUserEmotion576 = 576,
  // CUser::OnAndroidEmotion 0x14199A0; named after its handler.
  kUserAndroidEmotion = 577,
  // CUserLocal::OnPacket -> CUser::OnEffect 0x14659E0; named after its handler.
  kUserEffect578 = 578,
  // CUserLocal::OnTeleport 0x14D60F0; KMST LP_UserTeleport (same handler).
  kUserTeleport = 579,
  // CUserLocal::OnPacket -> sub_14ABCB0 0x14ABCB0; meaning unknown.
  kUnknownUser581 = 581,
  // CUserLocal::OnPacket -> sub_1499150 0x1499150; meaning unknown.
  kUnknownUser582 = 582,
  // CUserLocal::OnPacket -> sub_14C8270 0x14C8270; meaning unknown.
  kUnknownUser583 = 583,
  // CUserLocal::OnPacket -> sub_1499190 0x1499190; meaning unknown.
  kUnknownUser584 = 584,
  // CUserLocal::OnPacket -> sub_148CAB0 0x148CAB0; meaning unknown.
  kUnknownUser585 = 585,
  // CUserLocal::OnPacket -> sub_148CB10 0x148CB10; meaning unknown.
  kUnknownUser586 = 586,
  // CUserLocal::OnPacket -> sub_14C83C0 0x14C83C0; meaning unknown.
  kUnknownUser587 = 587,
  // CUserLocal::OnNotifyHPDecByField 0x14D61B0; KMST LP_NotifyHPDecByField.
  kNotifyHPDecByField = 588,
  // sub_14CA890 0x14CA890; KMST LP_UserPetSkillChanged (order).
  kUserPetSkillChanged = 589,
  // CUserLocal::OnBalloonMsg 0x14C3F50; KMST LP_UserBalloonMsg (same handler).
  kUserBalloonMsg = 590,
  // CUserLocal::OnPacket -> sub_14ADD40 0x14ADD40; meaning unknown.
  kUnknownUser591 = 591,
  // CUserLocal::OnPacket -> sub_14ADDF0 0x14ADDF0; meaning unknown.
  kUnknownUser592 = 592,
  // CUserLocal::OnPacket -> sub_14CBBB0 0x14CBBB0; meaning unknown.
  kUnknownUser593 = 593,
  // CUserLocal::OnPacket -> sub_148B8A0 0x148B8A0; meaning unknown.
  kUnknownUser595 = 595,
  // CUserLocal::OnPacket -> sub_148B910 0x148B910; meaning unknown.
  kUnknownUser596 = 596,
  // CUserLocal::OnPacket -> sub_148B940 0x148B940; meaning unknown.
  kUnknownUser597 = 597,
  // CUserLocal::OnPacket -> sub_14D6660 0x14D6660; meaning unknown.
  kUnknownUser598 = 598,
  // CUserLocal::OnPacket -> sub_148B810 0x148B810; meaning unknown.
  kUnknownUser599 = 599,
  // CUserLocal::OnPacket -> sub_1504C60 0x1504C60; meaning unknown.
  kUnknownUser600 = 600,
  // CUserLocal::OnSetStandAloneMode 0x148B870; KMST LP_SetStandAloneMode.
  kSetStandAloneMode = 601,
  // CUserLocal::OnHireTutor 0x14A2DC0; KMST LP_UserHireTutor (same handler).
  kUserHireTutor = 602,
  // CUserLocal::OnTutorMsg 0x14AE3E0; KMST LP_UserTutorMsg (same handler).
  kUserTutorMsg = 603,
  // CUserLocal::OnHireTutorById 0x14A2D80; KMST LP_UserHireTutorById.
  kUserHireTutorById = 604,
  // CUserLocal::OnSetPartner 0x14A2F90; KMST LP_UserSetPartner (same handler).
  kUserSetPartner = 605,
  // CUserLocal::OnSetPartnerAction 0x1491E20; KMST LP_UserSetPartnerAction.
  kUserSetPartnerAction = 606,
  // sub_14C47A0 0x14C47A0; KMST LP_UserSetPartnerForceFlip (order).
  kUserSetPartnerForceFlip = 607,
  // sub_14C47F0 0x14C47F0; KMST LP_UserSwitchRP (order).
  kUserSwitchRP = 608,
  // CUserLocal::OnPacket -> sub_148BAF0 0x148BAF0; KMST LP_ModCombo (order).
  kModCombo = 609,
  // sub_14AE780 0x14AE780; KMST LP_IncComboByComboRecharge (order).
  kIncComboByComboRecharge = 610,
  // sub_14AE630 0x14AE630; KMST LP_SetRadioSchedule (order).
  kSetRadioSchedule = 611,
  // sub_1488670 0x1488670; KMST LP_UserOpenSkillGuide (order).
  kUserOpenSkillGuide = 612,
  // sub_14AE6E0 0x14AE6E0; KMST LP_UserNoticeMsg (order).
  kUserNoticeMsg = 613,
  // CUserLocal::OnPacket -> sub_14CCC70 0x14CCC70; KMST LP_UserChatMsg (order).
  kUserChatMsg = 614,
  // CUserLocal::OnSetUtilDlg 0x14AE820; KMST LP_UserSetUtilDlg (same handler).
  kUserSetUtilDlg = 615,
  // CUserLocal::OnBuffzoneEffect 0x14A7760; KMST LP_UserBuffzoneEffect.
  kUserBuffzoneEffect = 616,
  // CUserLocal::OnPacket -> sub_148CA50 0x148CA50; meaning unknown.
  kUnknownUser617 = 617,
  // CUserLocal::OnPacket -> sub_1504F80 0x1504F80; meaning unknown.
  kUnknownUser618 = 618,
  // CUserLocal::OnPacket -> sub_14D6B40 0x14D6B40; meaning unknown.
  kUnknownUser619 = 619,
  // CUserLocal::OnPacket -> sub_140DB60 0x140DB60; meaning unknown.
  kUnknownUser620 = 620,
  // CUserLocal::OnPacket -> sub_14AEBC0 0x14AEBC0; meaning unknown.
  kUnknownUser621 = 621,
  // CUserLocal::OnPacket -> sub_1486DF0 0x1486DF0; meaning unknown.
  kUnknownUser622 = 622,
  // CUserLocal::OnPacket -> sub_149F620 0x149F620; meaning unknown.
  kUnknownUser623 = 623,
  // CUserLocal::OnPacket -> sub_149EB80 0x149EB80; meaning unknown.
  kUnknownUser624 = 624,
  // CUserLocal::OnPacket -> sub_14CD4C0 0x14CD4C0; meaning unknown.
  kUnknownUser625 = 625,
  // CUserLocal::OnPacket -> sub_1494630 0x1494630; meaning unknown.
  kUnknownUser626 = 626,
  // CUserLocal::OnPacket -> sub_1494800 0x1494800; meaning unknown.
  kUnknownUser627 = 627,
  // CUserLocal::OnPacket -> sub_14CE2E0 0x14CE2E0; meaning unknown.
  kUnknownUser628 = 628,
  // CUserLocal::OnPacket -> sub_14CE5B0 0x14CE5B0; meaning unknown.
  kUnknownUser629 = 629,
  // CUserLocal::OnPacket -> sub_14CE650 0x14CE650; meaning unknown.
  kUnknownUser630 = 630,
  // CUserLocal::OnPacket -> sub_14CE6D0 0x14CE6D0; meaning unknown.
  kUnknownUser631 = 631,
  // CUserLocal::OnPacket -> sub_14A01F0 0x14A01F0; meaning unknown.
  kUnknownUser632 = 632,
  // CUserLocal::OnPacket -> sub_1488720 0x1488720; meaning unknown.
  kUnknownUser633 = 633,
  // CUserLocal::OnPacket -> sub_1489330 0x1489330; meaning unknown.
  kUnknownUser634 = 634,
  // CUserLocal::OnGatherRequestResult 0x14AF370; KMST LP_GatherRequestResult.
  kGatherRequestResult = 635,
  // CUserLocal::OnRuneStoneUseAck 0x14AF3F0; KMST LP_RuneStoneUseAck.
  kRuneStoneUseAck = 636,
  // CUserLocal::OnBagItemUseResult 0x14B9FD0; KMST LP_UserBagItemUseResult.
  kUserBagItemUseResult = 637,
  // CUserLocal::OnRandomTeleportKey 0x148BC70; KMST LP_RandomTeleportKey.
  kRandomTeleportKey = 638,
  // sub_14AE5F0 0x14AE5F0; KMST LP_SetGagePoint (order).
  kSetGagePoint = 639,
  // OnInGameDirectionEvent 0x8F7FF0; v176 IN_GAME_DIRECTION_EVENT (order).
  kInGameDirectionEvent = 640,
  // sub_14CD640 0x14CD640; KMST LP_MedalReissueResult (order).
  kMedalReissueResult = 641,
  // CUserLocal::OnDodgeSkillReady 0x1533CA0; KMST LP_DodgeSkillReady.
  kDodgeSkillReady = 642,
  // CUserLocal::OnRemoveMicroBuffSkill 0x1531BF0; KMST LP_RemoveMicroBuffSkill.
  kRemoveMicroBuffSkill = 643,
  // CUserLocal::OnVideoByScript 0x14B23D0; v176 VIDEO_BY_SCRIPT (order).
  kVideoByScript = 644,
  // sub_149C7E0 0x149C7E0; KMST LP_RewardMobListResult (order).
  kRewardMobListResult = 645,
  // 0x14C4970; v176 INC_JUDGEMENT_STACK_RESPONSE (order).
  kIncJudgementStackResponse = 646,
  // CUserLocal::OnIncCharmByCashPRMsg 0x148BE80; KMST LP_IncCharmByCashPRMsg.
  kIncCharmByCashPRMsg = 647,
  // sub_14CD9F0 0x14CD9F0; KMST LP_SetBuffProtector (order).
  kSetBuffProtector = 648,
  // sub_148B990 0x148B990; KMST LP_ChangeLarknessStack (order).
  kChangeLarknessStack = 649,
  // sub_1491AB0 0x1491AB0; KMST LP_DetonateBomb (order).
  kDetonateBomb = 650,
  // CUserLocal::OnAggroRankInfoName 0x1526400; v176 AGGRO_RANK_INFO_NAME.
  kAggroRankInfoName = 651,
  // sub_148BEC0 0x148BEC0; KMST LP_DeathCountInfo (order).
  kDeathCountInfo = 652,
  // sub_148BEC0 0x148BEC0; KMST LP_IndividualDeathCountInfo (order).
  kIndividualDeathCountInfo = 653,
  // CUserLocal::OnSetDressChanged 0x149A500; v176 SET_DRESS_CHANGED (order).
  kSetDressChanged = 654,
  // 0x148BEA0; KMST LP_UserSeverAckMobZoneStateChange (same handler).
  kUserSeverAckMobZoneStateChange = 655,
  // sub_869CB0 -> sub_869B20 0x869B20; KMST LP_SummonEventRank (order).
  kSummonEventRank = 656,
  // OnEventReward 0x8699E0; v176 FIELD_SUMMONEVENT_EVENT_REWARD (order).
  kFieldSummoneventEventReward = 657,
  // CUserLocal::OnRandomEmotion 0x14937C0; KMST LP_UserRandomEmotion.
  kUserRandomEmotion = 658,
  // OnSetFlipTheCoinEnabled 0x148BF70; v176 SET_FLIP_THE_COIN_ENABLED (order).
  kSetFlipTheCoinEnabled = 659,
  // CUserLocal::OnTrickOrTreatResult 0x148BF90; KMST LP_UserTrickOrTreatResult.
  kUserTrickOrTreatResult = 660,
  // CUserLocal::OnGiantPetBuff 0x148BFD0; KMST LP_UserGiantPetBuff.
  kUserGiantPetBuff = 661,
  // CUserLocal::OnB2BodyResult 0x14DADB0; KMST LP_UserB2BodyResult.
  kUserB2BodyResult = 662,
  // CUserLocal::OnSetDead 0x14A9640; KMST LP_SetDead (same handler).
  kSetDead = 663,
  // CUserLocal::OnExpiredNotice 0x14B3A70; named after its handler.
  kUserExpiredNotice = 664,
  // CUserLocal::OnDoLotteryUI 0x148BB30; named after its handler.
  kUserDoLotteryUI = 665,
  // CUserLocal::OnRouletteStart 0x148BC30; KMST LP_UserRouletteStart.
  kUserRouletteStart = 666,
  // CUserLocal::OnSitOnTimeCapsule 0x14AEC10; KMST LP_UserSitOnTimeCapsule.
  kUserSitOnTimeCapsule = 667,
  // CUserLocal::OnSitOnDummyPortableChair 0x14AEC50; named after its handler.
  kUserSitOnDummyPortableChair = 668,
  // CUserLocal::OnGoMonsterFarm 0x1488700; KMST LP_UserGoMonsterFarm.
  kUserGoMonsterFarm = 669,
  // 0x14AECA0; KMST LP_UserMonsterLifeInviteItemResult (same handler).
  kUserMonsterLifeInviteItemResult = 670,
  // CUserLocal::OnPhotoGetResult 0x148C0F0; KMST LP_PhotoGetResult.
  kPhotoGetResult = 671,
  // CUserLocal::OnFinalAttackRequest 0x149CBA0; KMST LP_UserFinalAttackRequest.
  kUserFinalAttackRequest = 672,
  // CUserLocal::OnSetGun 0x1498CC0; KMST LP_UserSetGun (same handler).
  kUserSetGun = 673,
  // CUserLocal::OnSetAmmo 0x1498DC0; KMST LP_UserSetAmmo (same handler).
  kUserSetAmmo = 674,
  // sub_14A2830 0x14A2830; KMST LP_UserCreateGun (order).
  kUserCreateGun = 675,
  // CUserLocal::OnClearGun 0x1491660; KMST LP_UserClearGun (same handler).
  kUserClearGun = 676,
  // 0x1498E30; v176 RESULT_SHOOT_ATTACK_IN_FPS_MODE (order).
  kResultShootAttackInFpsMode = 677,
  // 0x14B3D90; KMST LP_MirrorDungeonEnterFail (same handler).
  kMirrorDungeonEnterFail = 678,
  // 0x148C1C0; KMST LP_MirrorDungeonUnitCleared (same handler).
  kMirrorDungeonUnitCleared = 679,
  // sub_1488B20 0x1488B20; KMST LP_MirrorDungeonDetail (order).
  kMirrorDungeonDetail = 680,
  // CUserLocal::OnMirrorDungeonRecord 0x14B40E0; KMST LP_MirrorDungeonRecord.
  kMirrorDungeonRecord = 681,
  // CUserLocal::OnOpenURL 0x14B4330; KMST LP_UserOpenURL (same handler).
  kUserOpenURL = 682,
  // sub_15391B0 0x15391B0; KMST LP_ZeroCombatRecovery (order).
  kZeroCombatRecovery = 683,
  // CUserLocal::OnMirrorStudyUIOpen 0x148C220; KMST LP_MirrorStudyUIOpen.
  kMirrorStudyUIOpen = 684,
  // sub_1499FA0 0x1499FA0; KMST LP_SkillCooltimeReduce (order).
  kSkillCooltimeReduce = 685,
  // CUserLocal::OnMirrorReadingUIOpen 0x148C270; KMST LP_MirrorReadingUIOpen.
  kMirrorReadingUIOpen = 686,
  // 0x14A9930; v176 USER_CTRL_MOB_SKILL_Q_PUSH (order).
  kUserCtrlMobSkillQPush = 687,
  // CUserLocal::OnZeroLevelUpAlram 0x149CCF0; KMST LP_ZeroLevelUpAlram.
  kZeroLevelUpAlram = 688,
  // OnUserCtrlMobSkill_QPop 0x149CFB0; v176 USER_CTRL_MOB_SKILL_Q_POP (order).
  kUserCtrlMobSkillQPop = 689,
  // OnUserCtrlMobSkill_Fail 0x149D0A0; v176 USER_CTRL_MOB_SKILL_FAIL (order).
  kUserCtrlMobSkillFail = 690,
  // CUserLocal::OnForceSummonedRemove 0x1493A80; v176 FORCE_SUMMONED_REMOVE.
  kForceSummonedRemove = 691,
  // CUserLocal::OnPacket -> sub_149D210 0x149D210; KMST LP_UserRespawn (order).
  kUserRespawn = 692,
  // 0x149D150; v176 USER_CTRL_MOB_SKILL_FORCED_POP (order).
  kUserCtrlMobSkillForcedPop = 693,
  // CUserLocal::OnMonsterBattleCapture 0x1492F00; KMST LP_MonsterBattleCapture.
  kMonsterBattleCapture = 694,
  // CUserLocal::OnIsUniverse 0x14C10E0; KMST LP_IsUniverse (same handler).
  kIsUniverse = 695,
  // CUserLocal::OnPortalGroup 0x1493BD0; v176 PORTAL_GROUP (order).
  kPortalGroup = 696,
  // CUserLocal::OnSetMovable 0x148C5F0; KMST LP_SetMovable (same handler).
  kSetMovable = 697,
  // 0x148C610; v176 USER_CTRL_MOB_SKILL_PUSH_COOL_TIME (order).
  kUserCtrlMobSkillPushCoolTime = 698,
  // CUserLocal::OnMoveParticleEff 0x14B4A40; KMST LP_MoveParticleEff.
  kMoveParticleEff = 699,
  // 0x148F170; KMST LP_UserDoActiveEventSkillByScript (same handler).
  kUserDoActiveEventSkillByScript = 700,
  // 0x148C6A0; v176 SET_STATUSBAR_JOB_NAME_BLUR (order).
  kSetStatusbarJobNameBlur = 701,
  // sub_148C6E0 0x148C6E0; KMST LP_RuneStoneSkillAck (order).
  kRuneStoneSkillAck = 702,
  // CUserLocal::ResetRuneStoneAction 0x14A4220; v176 RESET_RUNE_STONE_ACTION.
  kResetRuneStoneAction = 703,
  // 0x14CDF30; v176 MOVE_TO_CONTENTS_CANNOT_MIGRATE (order).
  kMoveToContentsCannotMigrate = 704,
  // CUserLocal::OnPlayAmbientSound 0x14C4D30; KMST LP_PlayAmbientSound.
  kPlayAmbientSound = 705,
  // CUserLocal::OnStopAmbientSound 0x14B4C20; KMST LP_StopAmbientSound.
  kStopAmbientSound = 706,
  // 0x149E180; KMST LP_FlameWizardElementFlameSummon (same handler).
  kFlameWizardElementFlameSummon = 707,
  // CUserLocal::OnCameraMode 0x14C4DD0; KMST LP_UserCameraMode (same handler).
  kUserCameraMode = 708,
  // CUserLocal::OnSpotlightToCharacter 0x148C740; KMST LP_SpotlightToCharacter.
  kSpotlightToCharacter = 709,
  // CUserLocal::OnBossPartyCheckDone 0x1488D30; v176 BOSS_PARTY_CHECK_DONE.
  kBossPartyCheckDone = 710,
  // CUserLocal::OnFreeLookChangeUIOpen 0x1493C70; KMST LP_FreeLookChangeUIOpen.
  kFreeLookChangeUIOpen = 711,
  // 0x14B4E20; KMST LP_FreeLookChangeSuccess (same handler).
  kFreeLookChangeSuccess = 712,
  // sub_149E250 0x149E250; KMST LP_SetGrayBackGround (order).
  kSetGrayBackGround = 713,
  // CUserLocal::OnGetNpcCurrentAction 0x14B5040; KMST LP_GetNpcCurrentAction.
  kGetNpcCurrentAction = 714,
  // CUserLocal::OnCameraRotation 0x148E9E0; KMST LP_CameraRotation.
  kCameraRotation = 715,
  // CUserLocal::OnPacket -> sub_14B6690 0x14B6690; meaning unknown.
  kUnknownUser716 = 716,
  // CUserLocal::OnUserSetFieldFloating 0x149E630; KMST LP_UserSetFieldFloating.
  kUserSetFieldFloating = 717,
  // CUserLocal::OnAddPopupSay 0x14B5310; KMST LP_AddPopupSay (same handler).
  kAddPopupSay = 718,
  // sub_1488E00 0x1488E00; KMST LP_RemovePopupSay (order).
  kRemovePopupSay = 719,
  // CUserLocal::OnPacket -> sub_1493F70 0x1493F70; KMST LP_JaguarSkill (order).
  kJaguarSkill = 720,
  // CUserLocal::OnActionLayerRelmove 0x148C7C0; v176 ACTION_LAYER_RELMOVE.
  kActionLayerRelmove = 721,
  // sub_14A4360 0x14A4360; KMST LP_UserClientResolutionRequest (order).
  kUserClientResolutionRequest = 722,
  // 0x1532350; KMST LP_UserBonusAttackRequest (same handler).
  kUserBonusAttackRequest = 723,
  // CUserLocal::OnJaguarActive 0x14940A0; KMST LP_JaguarActive (same handler).
  kJaguarActive = 724,
  // CUserLocal::OnPacket -> sub_1489090 0x1489090; meaning unknown.
  kUnknownUser725 = 725,
  // CUserLocal::OnPacket -> sub_14B5450 0x14B5450; meaning unknown.
  kUnknownUser726 = 726,
  // CUserLocal::OnPacket -> sub_14892D0 0x14892D0; meaning unknown.
  kUnknownUser727 = 727,
  // CUserLocal::OnPacket -> sub_14B55D0 0x14B55D0; meaning unknown.
  kUnknownUser728 = 728,
  // CUserLocal::OnPacket -> sub_14892F0 0x14892F0; meaning unknown.
  kUnknownUser729 = 729,
  // CUserLocal::OnPacket -> sub_14303E0 0x14303E0; meaning unknown.
  kUnknownUser730 = 730,
  // CUserLocal::OnPacket -> sub_14A4540 0x14A4540; meaning unknown.
  kUnknownUser731 = 731,
  // CUserLocal::OnPacket -> sub_14A4590 0x14A4590; meaning unknown.
  kUnknownUser732 = 732,
  // CUserLocal::OnPacket -> sub_14A45E0 0x14A45E0; meaning unknown.
  kUnknownUser733 = 733,
  // CUserLocal::OnPacket -> sub_1544910 0x1544910; meaning unknown.
  kUnknownUser734 = 734,
  // CUserLocal::OnPacket -> sub_148CC40 0x148CC40; meaning unknown.
  kUnknownUser735 = 735,
  // CUserLocal::OnPacket -> sub_14C4E00 0x14C4E00; meaning unknown.
  kUnknownUser736 = 736,
  // CUserLocal::OnPacket -> sub_14AA1A0 0x14AA1A0; meaning unknown.
  kUnknownUser737 = 737,
  // CUserLocal::OnPacket -> sub_140F9D0 0x140F9D0; meaning unknown.
  kUnknownUser738 = 738,
  // CUserLocal::OnPacket -> sub_1411170 0x1411170; meaning unknown.
  kUnknownUser739 = 739,
  // CUserLocal::OnPacket -> sub_1412E60 0x1412E60; meaning unknown.
  kUnknownUser740 = 740,
  // CUserLocal::OnPacket -> sub_141F830 0x141F830; meaning unknown.
  kUnknownUser741 = 741,
  // CUserLocal::OnPacket -> sub_784C30 0x784C30; meaning unknown.
  kUnknownUser742 = 742,
  // CUserLocal::OnPacket -> sub_14B5B20 0x14B5B20; meaning unknown.
  kUnknownUser743 = 743,
  // CUserLocal::OnPacket -> sub_14B5E20 0x14B5E20; meaning unknown.
  kUnknownUser744 = 744,
  // CUserLocal::OnSkillCooltimeSetM 0x1499F20; KMST LP_SkillCooltimeSetM.
  kSkillCooltimeSetM = 745,
  // CSummonedPool::OnPacket -> sub_D67910 0xD67910; meaning unknown.
  kUnknownSummoned747 = 747,
  // CSummonedPool::OnPacket -> sub_D672C0 0xD672C0; meaning unknown.
  kUnknownSummoned748 = 748,
  // CSummonedPool::OnMove 0xD662E0; KMST LP_SummonedMove (same handler).
  kSummonedMove = 749,
  // sub_D66310 0xD66310; KMST LP_SummonedAttack (order).
  kSummonedAttack = 750,
  // CSummonedPool::OnAttackPvP 0xD663A0; KMST LP_SummonedAttackPvP.
  kSummonedAttackPvP = 751,
  // CSummonedPool::OnSetReference 0xD663D0; KMST LP_SummonedSetReference.
  kSummonedSetReference = 752,
  // sub_D66340 0xD66340; KMST LP_SummonedSkill (order).
  kSummonedSkill = 753,
  // CSummonedPool::OnSkillPvP 0xD66430; KMST LP_SummonedSkillPvP.
  kSummonedSkillPvP = 754,
  // CSummonedPool::OnPacket -> sub_D66460 0xD66460; meaning unknown.
  kUnknownSummoned755 = 755,
  // CSummonedPool::OnPacket -> sub_D66490 0xD66490; meaning unknown.
  kUnknownSummoned756 = 756,
  // CSummonedPool::OnSetResist 0xD664C0; named after its handler.
  kSummonedSetResist = 757,
  // CSummonedPool::OnSummonedActionChange 0xD66400; named after its handler.
  kSummonedActionChange = 758,
  // CSummonedPool::OnPacket -> sub_D664F0 0xD664F0; meaning unknown.
  kUnknownSummoned759 = 759,
  // CSummonedPool::OnHit 0xD66370; KMST LP_SummonedHit (same handler).
  kSummonedHit = 760,
  // CMobPool::OnMobEnterField 0xAF63D0; KMST LP_MobEnterField (same handler).
  kMobEnterField = 761,
  // CMobPool::OnMobLeaveField 0xAF5E10; KMST LP_MobLeaveField (same handler).
  kMobLeaveField = 762,
  // CMobPool::OnMobChangeController 0xAF66E0; KMST LP_MobChangeController.
  kMobChangeController = 763,
  // CMobPool::OnMobSetAfterAttack 0xAF26D0; KMST LP_MobSetAfterAttack.
  kMobSetAfterAttack = 764,
  // CMobPool::OnMobPacket -> sub_AE8840 0xAE8840; meaning unknown.
  kUnknownMob765 = 765,
  // CMobPool::OnMobPacket -> sub_AC3530 0xAC3530; meaning unknown.
  kUnknownMob766 = 766,
  // CMobPool::OnMobPacket -> sub_AEE890 0xAEE890; meaning unknown.
  kUnknownMob768 = 768,
  // CMobPool::OnMobPacket -> sub_AEE8E0 0xAEE8E0; meaning unknown.
  kUnknownMob769 = 769,
  // CMob::OnSuspendReset 0xAE0320; KMST LP_MobSuspendReset (same handler).
  kMobSuspendReset = 770,
  // CMobPool::OnMobPacket -> sub_AB8F60 0xAB8F60; KMST LP_MobAffected (order).
  kMobAffected = 771,
  // CMobPool::OnMobPacket -> sub_AE9030 0xAE9030; KMST LP_MobDamaged (order).
  kMobDamaged = 772,
  // CMob::OnSpecialEffectBySkill 0xAD56F0; KMST LP_MobSpecialEffectBySkill.
  kMobSpecialEffectBySkill = 773,
  // CMobPool::OnMobCrcKeyChanged 0xAF2A80; KMST LP_MobCrcKeyChanged.
  kMobCrcKeyChanged = 775,
  // CMobPool::OnMobPacket -> sub_AE90E0 0xAE90E0; meaning unknown.
  kUnknownMob776 = 776,
  // CMob::OnCatchEffect 0xAAE180; KMST LP_MobCatchEffect (same handler).
  kMobCatchEffect = 777,
  // CMob::OnStealEffect 0xABB8F0; KMST LP_MobStealEffect (same handler).
  kMobStealEffect = 778,
  // CMob::OnEffectByItem 0xAAE1C0; KMST LP_MobEffectByItem (same handler).
  kMobEffectByItem = 779,
  // CMob::OnMobSpeaking 0xAE1B50; KMST LP_MobSpeaking (same handler).
  kMobSpeaking = 780,
  // CMob::OnMobMessaging 0xAE1B80; KMST LP_MobMessaging (same handler).
  kMobMessaging = 781,
  // sub_AAEA00 0xAAEA00; KMST LP_MobSkillDelay (order).
  kMobSkillDelay = 782,
  // sub_AD8DB0 0xAD8DB0; KMST LP_MobRequestResultEscortInfo (order).
  kMobRequestResultEscortInfo = 783,
  // sub_AB4A30 0xAB4A30; KMST LP_MobEscortStopEndPermmision (order).
  kMobEscortStopEndPermmision = 784,
  // sub_AA9060 0xAA9060; KMST LP_MobEscortStopByScript (order).
  kMobEscortStopByScript = 785,
  // CMob::OnEscortStopSay 0xAE1D90; KMST LP_MobEscortStopSay (same handler).
  kMobEscortStopSay = 786,
  // CMob::OnEscortReturnBefore 0xAC7850; KMST LP_MobEscortReturnBefore.
  kMobEscortReturnBefore = 787,
  // CMob::OnNextAttack 0xAE9780; KMST LP_MobNextAttack (same handler).
  kMobNextAttack = 788,
  // CMobPool::OnMobPacket -> sub_AE95C0 0xAE95C0; meaning unknown.
  kUnknownMob789 = 789,
  // CMobPool::OnMobPacket -> sub_AE1BB0 0xAE1BB0; meaning unknown.
  kUnknownMob790 = 790,
  // CMobPool::OnMobPacket -> sub_AD5A40 0xAD5A40; meaning unknown.
  kUnknownMob791 = 791,
  // CMob::OnOnekillDamage 0xAA91B0; named after its handler.
  kMobOnekillDamage = 792,
  // CMob::OnAttackBlock 0xAB9280; KMST LP_MobAttackBlock (same handler).
  kMobAttackBlock = 793,
  // CMob::OnDamageShareInfoToLocal 0xAAEA60; KMST LP_MobDamageShareInfoToLocal.
  kMobDamageShareInfoToLocal = 794,
  // sub_AAEAA0 0xAAEAA0; KMST LP_MobDamageShareInfoToRemote (order).
  kMobDamageShareInfoToRemote = 795,
  // sub_AE2B90 0xAE2B90; KMST LP_BreakDownTimeZoneTimeOut (order).
  kBreakDownTimeZoneTimeOut = 796,
  // CMobPool::OnMobPacket -> sub_AAEA30 0xAAEA30; KMST LP_MoveAreaSet (order).
  kMoveAreaSet = 797,
  // sub_AEA2E0 0xAEA2E0; KMST LP_MobDoSkillByHit (order).
  kMobDoSkillByHit = 798,
  // CMob::OnCastingBarSkill 0xAE2690; KMST LP_CastingBarSkill (same handler).
  kCastingBarSkill = 799,
  // CMobPool::OnMobPacket -> sub_AB4ED0 0xAB4ED0; KMST LP_MobFlyTarget (order).
  kMobFlyTarget = 800,
  // CMob::OnBounceAttackSkill 0xAC79F0; KMST LP_BounceAttackSkill.
  kBounceAttackSkill = 801,
  // CMob::OnAreaInstallByHit 0xAC08E0; v176 MOB_AREA_INSTALL_BY_HIT (order).
  kMobAreaInstallByHit = 802,
  // CMob::OnLtrbDamageSkill 0xAAEFB0; v176 MOB_LTRB_DAMAGE_SKILL (order).
  kMobLtrbDamageSkill = 803,
  // CMob::OnSummonSubBody 0xAC9040; v176 MOB_SUMMSUB_BODY (order).
  kMobSummsubBody = 804,
  // CMob::OnLaserControl 0xAD3AE0; KMST LP_MobLaserControl (same handler).
  kMobLaserControl = 805,
  // CMobPool::OnMobPacket -> sub_AD1A70 0xAD1A70; meaning unknown.
  kUnknownMob806 = 806,
  // CMobPool::OnMobPacket -> sub_AB9530 0xAB9530; meaning unknown.
  kUnknownMob807 = 807,
  // CMobPool::OnMobPacket -> sub_AB53C0 0xAB53C0; meaning unknown.
  kUnknownMob808 = 808,
  // CMobPool::OnMobPacket -> sub_AE2040 0xAE2040; meaning unknown.
  kUnknownMob809 = 809,
  // CMobPool::OnMobPacket -> sub_AE1910 0xAE1910; meaning unknown.
  kUnknownMob810 = 810,
  // CMinionPool::OnMobEnterField 0xA9E4C0; named after its handler.
  kMinionMobEnterField = 812,
  // CMinionPool::OnMobLeaveField 0xA9D6A0; named after its handler.
  kMinionMobLeaveField = 813,
  // CMinionPool::OnMobChangeController 0xA9E740; named after its handler.
  kMinionMobChangeController = 814,
  // CMinionPool::OnMobGenBeyondSplit 0xA9E7D0; named after its handler.
  kMinionMobGenBeyondSplit = 815,
  // sub_B6CD70 -> inline case; meaning unknown.
  kUnknown816 = 816,
  // sub_B6CD70 -> inline case; meaning unknown.
  kUnknown817 = 817,
  // sub_B6CD70 -> sub_B6CD50 0xB6CD50; meaning unknown.
  kUnknown818 = 818,
  // sub_B6CD70 -> inline case; meaning unknown.
  kUnknown819 = 819,
  // CNpc::OnMove 0xB65E20; KMST LP_NpcMove (same handler).
  kNpcMove = 820,
  // CNpc::OnUpdateLimitedInfo 0xB62DA0; KMST LP_NpcUpdateLimitedInfo.
  kNpcUpdateLimitedInfo = 821,
  // sub_B61730 0xB61730; KMST LP_NpcShowQuizScore (order).
  kNpcShowQuizScore = 822,
  // sub_B61750 0xB61750; KMST LP_NpcShowQuizScoreAni (order).
  kNpcShowQuizScoreAni = 823,
  // CNpc::OnSetForceMove 0xB55620; v176 NPC_SET_FORCE_MOVE (order).
  kNpcSetForceMove = 824,
  // sub_B617A0 0xB617A0; KMST LP_ForceFlipByScript (order).
  kForceFlipByScript = 825,
  // CNpcPool::OnNpcPacket -> sub_B55670 0xB55670; KMST LP_NpcEmotion (order).
  kNpcEmotion = 826,
  // 0xB61800; v176 NPC_SET_CHARACTER_BASE_ACTION (order).
  kNpcSetCharacterBaseAction = 827,
  // CNpc::OnViewOrHide 0xB55700; KMST LP_NpcViewOrHide (same handler).
  kNpcViewOrHide = 828,
  // CNpc::OnPresentItemSet 0xB59CE0; KMST LP_NpcPresentItemSet (same handler).
  kNpcPresentItemSet = 829,
  // CNpcPool::OnNpcPacket -> sub_B55740 0xB55740; meaning unknown.
  kUnknownNpc830 = 830,
  // CNpcPool::OnNpcPacket -> sub_B5A500 0xB5A500; meaning unknown.
  kUnknownNpc831 = 831,
  // CNpcPool::OnNpcPacket -> sub_B568A0 0xB568A0; meaning unknown.
  kUnknownNpc832 = 832,
  // CNpc::OnLocalNpcRepeatEffect 0xB61BE0; named after its handler.
  kNpcLocalNpcRepeatEffect = 833,
  // CNpcPool::OnNpcPacket -> sub_B61680 0xB61680; meaning unknown.
  kUnknownNpc834 = 834,
  // sub_B6CD70 -> sub_B6BB30 0xB6BB30; meaning unknown.
  kUnknown835 = 835,
  // CEmployeePool::OnEmployeeEnterField 0x6FFA30; KMST LP_EmployeeEnterField.
  kEmployeeEnterField = 837,
  // CEmployeePool::OnEmployeeLeaveField 0x6FF8B0; KMST LP_EmployeeLeaveField.
  kEmployeeLeaveField = 838,
  // CEmployeePool::OnPacket -> inline case; meaning unknown.
  kUnknownEmployee839 = 839,
  // loc_6FA0B0 -> sub_6F83A0 0x6F83A0; meaning unknown.
  kUnknown840 = 840,
  // CMessageBoxPool::OnPacket -> sub_A869A0 0xA869A0; meaning unknown.
  kUnknownMessage843 = 843,
  // 0xA873A0; KMST LP_MessageBoxEnterField (same handler).
  kMessageBoxEnterField = 844,
  // inline case; KMST LP_MessageBoxLeaveField (order).
  kMessageBoxLeaveField = 845,
  // OnAffectedAreaCreated 0x4C6990; KMST LP_AffectedAreaCreated (same handler).
  kAffectedAreaCreated = 846,
  // CAffectedAreaPool::OnInstalledAreaFire 0x4C7100; named after its handler.
  kAffectedInstalledAreaFire = 847,
  // CAffectedAreaPool::OnPacket -> inline case; meaning unknown.
  kUnknownAffected848 = 848,
  // loc_D97C50 -> sub_D97000 0xD97000; meaning unknown.
  kUnknown849 = 849,
  // COpenGatePool::OnOpenGateCreated 0xBA2480; KMST LP_OpenGateCreated.
  kOpenGateCreated = 851,
  // COpenGatePool::OnPacket -> inline case; meaning unknown.
  kUnknownOpen852 = 852,
  // CReactorPool::OnReactorChangeState 0xC1BE70; KMST LP_ReactorChangeState.
  kReactorChangeState = 853,
  // CReactorPool::OnPacket -> sub_C1CB20 0xC1CB20; KMST LP_ReactorMove (order).
  kReactorMove = 854,
  // CReactorPool::OnReactorEnterField 0xC219F0; KMST LP_ReactorEnterField.
  kReactorEnterField = 855,
  // CReactorPool::OnReactorResetState 0xC20B50; named after its handler.
  kReactorResetState = 856,
  // CReactorPool::OnReactorLeaveField 0xC1BFB0; KMST LP_ReactorLeaveField.
  kReactorLeaveField = 857,
  // OnDecomposerCreated 0xBB2730; named after its handler.
  kPersonalDecomposerCreated = 858,
  // CPersonalMapObjectPoolCli::OnPacket -> inline case; meaning unknown.
  kUnknownPersonal859 = 859,
  // sub_856DC0 -> sub_8554F0 0x8554F0; meaning unknown.
  kUnknown860 = 860,
  // sub_856DC0 -> sub_856B20 0x856B20; meaning unknown.
  kUnknown861 = 861,
  // sub_856DC0 -> CField_SnowBall::OnSnowBallMsg 0x856B60; KMST LP_SnowBallMsg.
  kSnowBallMsg = 862,
  // sub_856DC0 -> sub_854E60 0x854E60; KMST LP_SnowBallTouch (order).
  kSnowBallTouch = 863,
  // CField_Coconut::OnCoconutHit 0x7DADC0; KMST LP_CoconutHit (same handler).
  kCoconutHit = 864,
  // sub_7DC9E0 -> sub_7DC830 0x7DC830; meaning unknown.
  kUnknown865 = 865,
  // sub_7F5A10 -> sub_7F59C0 0x7F59C0; meaning unknown.
  kUnknown866 = 866,
  // sub_7F5A10 -> sub_7F59F0 0x7F59F0; meaning unknown.
  kUnknown867 = 867,
  // sub_816100 -> sub_812A40 0x812A40; meaning unknown.
  kUnknown868 = 868,
  // CField_MonsterCarnival::OnPersonalCP 0x8124D0; named after its handler.
  kPersonalCP = 869,
  // CField_MonsterCarnival::OnTeamCScore 0x812C70; named after its handler.
  kTeamCScore = 870,
  // CField_MonsterCarnival::OnSpellCooltime 0x812500; named after its handler.
  kSpellCooltime = 871,
  // sub_816140 -> inline case; meaning unknown.
  kUnknown872 = 872,
  // sub_816140 -> inline case; meaning unknown.
  kUnknown873 = 873,
  // sub_816140 -> sub_815850 0x815850; meaning unknown.
  kUnknown874 = 874,
  // sub_816140 -> sub_815A50 0x815A50; meaning unknown.
  kUnknown875 = 875,
  // sub_816100 -> sub_815DD0 0x815DD0; meaning unknown.
  kUnknown876 = 876,
  // sub_816140 -> sub_815FD0 0x815FD0; meaning unknown.
  kUnknown877 = 877,
  // sub_876E80 -> sub_876D80 0x876D80; meaning unknown.
  kUnknown882 = 882,
  // CField::OnPacket -> sub_7AE670 0x7AE670; meaning unknown.
  kUnknownField884 = 884,
  // CField::OnPacket -> sub_7B1520 0x7B1520; meaning unknown.
  kUnknownField885 = 885,
  // sub_7E8FB0 -> sub_7E78E0 0x7E78E0; meaning unknown.
  kUnknown899 = 899,
  // sub_7E8FB0 -> sub_7E7900 0x7E7900; meaning unknown.
  kUnknown900 = 900,
  // sub_7E8FB0 -> sub_7E7920 0x7E7920; meaning unknown.
  kUnknown901 = 901,
  // sub_7E8FB0 -> inline case; meaning unknown.
  kUnknown902 = 902,
  // sub_7E8FB0 -> CField_Defense::OnResult 0x7E8500; named after its handler.
  kResult = 903,
  // sub_8352A0 -> inline case; meaning unknown.
  kUnknown904 = 904,
  // sub_83DA90 -> inline case; meaning unknown.
  kUnknown905 = 905,
  // sub_83DA90 -> sub_8357D0 0x8357D0; meaning unknown.
  kUnknown906 = 906,
  // sub_8352A0 -> inline case; meaning unknown.
  kUnknown907 = 907,
  // CField_FlyingKiteDrop::OnPointEffect 0x83D7D0; named after its handler.
  kPointEffect = 908,
  // sub_8351C0 -> sub_830CF0 0x830CF0; meaning unknown.
  kUnknown909 = 909,
  // sub_8351C0 -> sub_834EF0 0x834EF0; meaning unknown.
  kUnknown910 = 910,
  // sub_8351C0 -> CField_PvPHardCore::OnKill 0x8350E0; named after its handler.
  kKill = 911,
  // CField_PvPHardCore::OnHardCoreGauge 0x835160; named after its handler.
  kHardCoreGauge = 912,
  // CField_PvPHardCore::OnHardCoreLevelExp 0x831310; named after its handler.
  kHardCoreLevelExp = 913,
  // CField_PvPHardCore::OnEnter 0x834E90; named after its handler.
  kEnter = 914,
  // sub_8351C0 -> sub_831830 0x831830; meaning unknown.
  kUnknown915 = 915,
  // sub_8351C0 -> sub_831580 0x831580; meaning unknown.
  kUnknown916 = 916,
  // CField_PvPHardCore::OnChampionEffect 0x8311D0; named after its handler.
  kChampionEffect = 917,
  // sub_7DE240 -> sub_7DE220 0x7DE220; meaning unknown.
  kUnknown920 = 920,
  // sub_84A280 -> sub_847880 0x847880; meaning unknown.
  kUnknown921 = 921,
  // CField_RhythmGame::OnUserInfo 0x849B30; named after its handler.
  kUserInfo = 922,
  // CField_RhythmGame::OnGameResult 0x847C50; named after its handler.
  kGameResult = 923,
  // CField_RhythmGame::OnRegionResult 0x849270; named after its handler.
  kRegionResult = 924,
  // CField_RhythmGame::OnSpecialAttackResult 0x840450; named after its handler.
  kSpecialAttackResult = 925,
  // CField_RhythmGame::OnMobAttackEffect 0x849310; named after its handler.
  kMobAttackEffect = 926,
  // OnSpecialMissionEffect 0x849670; named after its handler.
  kSpecialMissionEffect = 927,
  // CField_RhythmGame::OnSpecialAttackEffect 0x849890; named after its handler.
  kSpecialAttackEffect = 928,
  // CField_RhythmGame::OnShowFeverEffect 0x8455A0; named after its handler.
  kShowFeverEffect = 929,
  // CField_RhythmGame::OnShowLongNoteEffect 0x845BA0; named after its handler.
  kShowLongNoteEffect = 930,
  // OnSpecialMissionSpotEffect 0x846DB0; named after its handler.
  kSpecialMissionSpotEffect = 931,
  // sub_84A280 -> sub_8404B0 0x8404B0; meaning unknown.
  kUnknown932 = 932,
  // CField_RhythmGame::OnUserName 0x847770; named after its handler.
  kUserName = 936,
  // CField::OnRankCreate 0x78E890; KMST LP_FieldRankCreate (same handler).
  kFieldRankCreate = 937,
  // CField::OnPacket -> sub_782910 0x782910; meaning unknown.
  kUnknownField938 = 938,
  // CField::OnPacket -> sub_782930 0x782930; meaning unknown.
  kUnknownField939 = 939,
  // CField_BossArena::OnFieldStateChange 0x7D7E90; named after its handler.
  kFieldStateChange = 952,
  // CField_BossArena::OnCurrentTeamInfo 0x7D7390; named after its handler.
  kCurrentTeamInfo = 953,
  // sub_7DA840 -> sub_7D73F0 0x7D73F0; meaning unknown.
  kUnknown954 = 954,
  // sub_7DA840 -> sub_E1F780 0xE1F780; meaning unknown.
  kUnknown955 = 955,
  // sub_7DA840 -> sub_E1D9C0 0xE1D9C0; meaning unknown.
  kUnknown956 = 956,
  // sub_7FF240 -> inline case; meaning unknown.
  kUnknown957 = 957,
  // CField_Hekaton::OnHekatonReadySkill 0x7F92B0; KMST LP_HekatonReadySkill.
  kHekatonReadySkill = 958,
  // CField_Hekaton::OnHekatonRankingInfo 0x7FCFF0; KMST LP_HekatonRankingInfo.
  kHekatonRankingInfo = 959,
  // sub_7FF240 -> sub_7FF220 0x7FF220; KMST LP_HekatonResult (order).
  kHekatonResult = 960,
  // sub_7DA840 -> CField_BossArena::OnScore 0x7D78E0; named after its handler.
  kScore = 961,
  // sub_7DA840 -> sub_7DA630 0x7DA630; KMST LP_BossArenaResultInfo (order).
  kBossArenaResultInfo = 962,
  // CField_Hekaton::OnUniverseBossHPInfo 0x7FA780; KMST LP_UniverseBossHPInfo.
  kUniverseBossHPInfo = 963,
  // CField_BossArena::OnFadeInOut 0x7D7440; named after its handler.
  kFadeInOut = 964,
  // CField_BossArena::OnSummonHeadGear 0x7D9E40; named after its handler.
  kSummonHeadGear = 965,
  // sub_7DA840 -> sub_7D83B0 0x7D83B0; meaning unknown.
  kUnknown966 = 966,
  // CField_BossArena::OnUserHPChanged 0x7D7A90; named after its handler.
  kUserHPChanged = 967,
  // CField::OnPacket -> sub_79FC40 0x79FC40; meaning unknown.
  kUnknownField975 = 975,
  // 0xC3B5C0; KMST LP_RuneStoneClearAndAllRegister (same handler).
  kRuneStoneClearAndAllRegister = 976,
  // CField::OnPacket -> sub_C39BA0 0xC39BA0; meaning unknown.
  kUnknownField977 = 977,
  // CField::OnPacket -> sub_C3B730 0xC3B730; meaning unknown.
  kUnknownField978 = 978,
  // sub_7D6E80 -> inline case; meaning unknown.
  kUnknown979 = 979,
  // CField::OnStarPlanetScreenWorldEvent 0x7888D0; named after its handler.
  kStarPlanetScreenWorldEvent = 980,
  // CField::OnFieldStateCreate 0x78EC20; named after its handler.
  kFieldStateCreate = 981,
  // CField::OnPacket -> sub_78C200 0x78C200; meaning unknown.
  kUnknownField982 = 982,
  // sub_869930 -> sub_868060 0x868060; meaning unknown.
  kUnknown983 = 983,
  // sub_869930 -> sub_868FA0 0x868FA0; meaning unknown.
  kUnknown984 = 984,
  // sub_869930 -> sub_869290 0x869290; meaning unknown.
  kUnknown985 = 985,
  // sub_869930 -> sub_8673D0 0x8673D0; meaning unknown.
  kUnknown986 = 986,
  // sub_869930 -> sub_8683B0 0x8683B0; meaning unknown.
  kUnknown987 = 987,
  // sub_869930 -> sub_8674F0 0x8674F0; meaning unknown.
  kUnknown988 = 988,
  // sub_869930 -> sub_8663A0 0x8663A0; meaning unknown.
  kUnknown989 = 989,
  // sub_876300 -> sub_86F320 0x86F320; meaning unknown.
  kUnknown998 = 998,
  // sub_876300 -> CField_TypingGame::OnEnter 0x876270; named after its handler.
  kEnter999 = 999,
  // sub_876300 -> sub_86F3A0 0x86F3A0; meaning unknown.
  kUnknown1000 = 1000,
  // sub_876300 -> sub_86ABA0 0x86ABA0; meaning unknown.
  kUnknown1001 = 1001,
  // CField_TypingGame::OnResetWordMob 0x875BB0; named after its handler.
  kResetWordMob = 1002,
  // CField_TypingGame::OnScoreInfo 0x876150; named after its handler.
  kScoreInfo = 1003,
  // CField_TypingGame::OnResultInfo 0x8707B0; named after its handler.
  kResultInfo = 1004,
  // sub_876300 -> sub_874BA0 0x874BA0; meaning unknown.
  kUnknown1005 = 1005,
  // sub_876300 -> sub_86ACD0 0x86ACD0; meaning unknown.
  kUnknown1006 = 1006,
  // CField_TypingGame::OnPointEffect 0x86B760; named after its handler.
  kPointEffect1007 = 1007,
  // sub_876300 -> sub_875290 0x875290; meaning unknown.
  kUnknown1008 = 1008,
  // CField_TypingGame::OnSummonWord 0x875840; named after its handler.
  kSummonWord = 1009,
  // sub_807EB0 -> sub_8021B0 0x8021B0; meaning unknown.
  kUnknown1010 = 1010,
  // sub_807EB0 -> sub_803020 0x803020; meaning unknown.
  kUnknown1011 = 1011,
  // sub_807EB0 -> sub_806F10 0x806F10; meaning unknown.
  kUnknown1012 = 1012,
  // sub_807EB0 -> sub_8071A0 0x8071A0; meaning unknown.
  kUnknown1013 = 1013,
  // sub_807EB0 -> sub_802160 0x802160; meaning unknown.
  kUnknown1014 = 1014,
  // sub_807EB0 -> sub_8021D0 0x8021D0; meaning unknown.
  kUnknown1015 = 1015,
  // CField_HundredOXQuiz::OnAnswerResult 0x802CA0; named after its handler.
  kAnswerResult = 1016,
  // CVoyageField_OnVoyagePacket 0x84C570; named after its handler.
  kVoyagePacket = 1017,
  // CField::OnPacket -> sub_7B1380 0x7B1380; meaning unknown.
  kUnknownField1018 = 1018,
  // CField_StarPlanetRps::OnGameInit 0x863F00; named after its handler.
  kGameInit = 1022,
  // sub_865700 -> sub_860900 0x860900; meaning unknown.
  kUnknown1023 = 1023,
  // sub_865700 -> sub_860970 0x860970; meaning unknown.
  kUnknown1024 = 1024,
  // sub_865700 -> sub_8631C0 0x8631C0; meaning unknown.
  kUnknown1025 = 1025,
  // sub_865700 -> sub_85FC10 0x85FC10; meaning unknown.
  kUnknown1026 = 1026,
  // sub_865700 -> sub_8606F0 0x8606F0; meaning unknown.
  kUnknown1027 = 1027,
  // sub_865700 -> sub_8631E0 0x8631E0; meaning unknown.
  kUnknown1028 = 1028,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1037 = 1037,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1038 = 1038,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1039 = 1039,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1040 = 1040,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1041 = 1041,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1042 = 1042,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1043 = 1043,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1044 = 1044,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1045 = 1045,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1046 = 1046,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1047 = 1047,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1048 = 1048,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1049 = 1049,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1050 = 1050,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1051 = 1051,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1052 = 1052,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1053 = 1053,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1054 = 1054,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1055 = 1055,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1056 = 1056,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1057 = 1057,
  // loc_782A00 -> virtual [ecx+189Ch]->vtable+0x4; meaning unknown.
  kUnknown1058 = 1058,
  // CField::OnPacket -> sub_7AE4D0 0x7AE4D0; meaning unknown.
  kUnknownField1059 = 1059,
  // sub_79D8B0 -> inline case; meaning unknown.
  kUnknown1072 = 1072,
  // CField::OnPacket -> sub_DA2E90 0xDA2E90; meaning unknown.
  kUnknownField1087 = 1087,
  // CField::OnPacket -> sub_C325D0 0xC325D0; meaning unknown.
  kUnknownField1090 = 1090,
  // CField::OnPacket -> sub_C35510 0xC35510; meaning unknown.
  kUnknownField1091 = 1091,
  // CField::OnPacket -> sub_C37700 0xC37700; meaning unknown.
  kUnknownField1092 = 1092,
  // CUIMessenger::OnPacket 0x10C1110; named after its handler.
  kUPacket1093 = 1093,
  // CMiniRoomBaseDlg::OnPacketBase 0xAA3590; named after its handler.
  kMiniPacketBase = 1094,
  // CField::OnSetCashShopInitialItem 0x79F9E0; KMST LP_SetCashShopInitialItem.
  kSetCashShopInitialItem = 1095,
  // sub_782870 0x782870; KMST LP_TryMigrateCashShop (order).
  kTryMigrateCashShop = 1096,
  // sub_86A420 -> CField_Tournament::OnTournament 0x869E40; KMST LP_Tournament.
  kTournament = 1097,
  // 0x869D70; KMST LP_TournamentMatchTable (same handler).
  kTournamentMatchTable = 1098,
  // OnTournamentSetPrize 0x86A040; KMST LP_TournamentSetPrize (same handler).
  kTournamentSetPrize = 1099,
  // sub_86A420 -> sub_86A2C0 0x86A2C0; meaning unknown.
  kUnknown1100 = 1100,
  // sub_86A420 -> inline case; meaning unknown.
  kUnknown1101 = 1101,
  // sub_876BF0 -> sub_8764C0 0x8764C0; meaning unknown.
  kUnknown1102 = 1102,
  // sub_876BF0 -> sub_876BE0 0x876BE0; meaning unknown.
  kUnknown1103 = 1103,
  // CField::OnPacket -> sub_BA9A70 0xBA9A70; meaning unknown.
  kUnknownField1104 = 1104,
  // CCashShop_OnPacket -> sub_5DF270 0x5DF270; meaning unknown.
  kUnknownCash1105 = 1105,
  // CCashShop_OnPacket -> sub_5E2750 0x5E2750; meaning unknown.
  kUnknownCash1106 = 1106,
  // CCashShop_OnPacket -> sub_5E3170 0x5E3170; meaning unknown.
  kUnknownCash1107 = 1107,
  // CCashShop_OnPacket -> sub_5D87B0 0x5D87B0; meaning unknown.
  kUnknownCash1108 = 1108,
  // CCashShop_OnPacket -> sub_5BA8E0 0x5BA8E0; meaning unknown.
  kUnknownCash1110 = 1110,
  // CCashShop_OnPacket -> sub_5D7E60 0x5D7E60; meaning unknown.
  kUnknownCash1112 = 1112,
  // CCashShop_OnPacket -> sub_5D8780 0x5D8780; meaning unknown.
  kUnknownCash1114 = 1114,
  // CCashShop_OnPacket -> sub_5DB1A0 0x5DB1A0; meaning unknown.
  kUnknownCash1115 = 1115,
  // CCashShop_OnPacket -> sub_5E2120 0x5E2120; meaning unknown.
  kUnknownCash1117 = 1117,
  // CCashShop_OnPacket -> sub_5DA740 0x5DA740; meaning unknown.
  kUnknownCash1118 = 1118,
  // CCashShop_OnPacket -> sub_5E2280 0x5E2280; meaning unknown.
  kUnknownCash1120 = 1120,
  // CCashShop_OnPacket -> sub_5DE780 0x5DE780; meaning unknown.
  kUnknownCash1121 = 1121,
  // CCashShop_OnPacket -> sub_5DEA50 0x5DEA50; meaning unknown.
  kUnknownCash1122 = 1122,
  // CCashShop_OnPacket -> sub_5DE370 0x5DE370; meaning unknown.
  kUnknownCash1123 = 1123,
  // CCashShop_OnPacket -> sub_5DE370 0x5DE370; meaning unknown.
  kUnknownCash1124 = 1124,
  // CCashShop_OnPacket -> sub_5D7FF0 0x5D7FF0; meaning unknown.
  kUnknownCash1125 = 1125,
  // CCashShop_OnPacket -> sub_5D9620 0x5D9620; meaning unknown.
  kUnknownCash1128 = 1128,
  // CCashShop_OnPacket -> sub_5DEC90 0x5DEC90; meaning unknown.
  kUnknownCash1129 = 1129,
  // CCashShop_OnPacket -> sub_5D8820 0x5D8820; meaning unknown.
  kUnknownCash1133 = 1133,
  // CCashShop_OnPacket -> sub_5DEEA0 0x5DEEA0; meaning unknown.
  kUnknownCash1135 = 1135,
  // CCashShop_OnPacket -> sub_5DF120 0x5DF120; meaning unknown.
  kUnknownCash1136 = 1136,
  // CCashShop_OnPacket -> sub_5E36D0 0x5E36D0; meaning unknown.
  kUnknownCash1137 = 1137,
  // loc_7248B0 -> sub_724660 0x724660; meaning unknown.
  kUnknown1154 = 1154,
  // CEventGroupMan::OnInvitation 0x724780; named after its handler.
  kEventInvitation = 1155,
  // CEventGroupMan::OnInvitationFail 0x723FA0; named after its handler.
  kEventInvitationFail = 1156,
  // loc_7248B0 -> sub_724030 0x724030; meaning unknown.
  kUnknown1157 = 1157,
  // CEventGroupMan::OnEventGroupInfo 0x7241A0; KMST LP_EventGroupInfo.
  kEventGroupInfo = 1158,
  // CStarPlanetMatchingMan::OnOpenUI 0xCFF570; named after its handler.
  kStarOpenUI = 1164,
  // loc_CFFD20 -> sub_CFF020 0xCFF020; meaning unknown.
  kUnknown1165 = 1165,
  // loc_CFFD20 -> sub_CFF060 0xCFF060; meaning unknown.
  kUnknown1166 = 1166,
  // loc_CFFD20 -> sub_CFF090 0xCFF090; meaning unknown.
  kUnknown1167 = 1167,
  // loc_CFFD20 -> sub_CFF0C0 0xCFF0C0; meaning unknown.
  kUnknown1168 = 1168,
  // loc_CFFD20 -> sub_CFF0F0 0xCFF0F0; meaning unknown.
  kUnknown1169 = 1169,
  // loc_CFEE30 -> sub_CFED00 0xCFED00; meaning unknown.
  kUnknown1172 = 1172,
  // OnRegisterInvitationAck 0xCFE720; named after its handler.
  kStarRegisterInvitationAck = 1173,
  // CField::OnPacket -> sub_8BB230 0x8BB230; meaning unknown.
  kUnknownField1176 = 1176,
  // OnPetConsumeItemInit 0x8BAA20; KMST LP_PetConsumeItemInit (same handler).
  kPetConsumeItemInit = 1177,
  // 0x8BAA50; KMST LP_PetConsumeMPItemInit (same handler).
  kPetConsumeMPItemInit = 1178,
  // CField::OnPacket -> sub_8BAA80 0x8BAA80; meaning unknown.
  kUnknownField1179 = 1179,
  // loc_A3E160 -> sub_A3DD20 0xA3DD20; meaning unknown.
  kUnknown1183 = 1183,
  // loc_A3E160 -> sub_A3D700 0xA3D700; meaning unknown.
  kUnknown1184 = 1184,
  // loc_782820 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1195 = 1195,
  // loc_782820 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1196 = 1196,
  // loc_782820 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1197 = 1197,
  // loc_7828D0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1198 = 1198,
  // loc_7828D0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1199 = 1199,
  // loc_7828D0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1200 = 1200,
  // loc_7828D0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1201 = 1201,
  // loc_7828D0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1202 = 1202,
  // loc_7828D0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1203 = 1203,
  // CField::OnInheritance -> inline case; meaning unknown.
  kUnknownField1205 = 1205,
  // loc_7828F0 -> virtual dword_1E27DC8->vtable+0x58; meaning unknown.
  kUnknown1208 = 1208,
  // loc_7828F0 -> virtual dword_1E27DC8->vtable+0x58; meaning unknown.
  kUnknown1209 = 1209,
  // loc_7828F0 -> virtual dword_1E27DC8->vtable+0x58; meaning unknown.
  kUnknown1210 = 1210,
  // CFieldAttackObjPool::OnObjCreatePacket 0x87C790; named after its handler.
  kObjCreatePacket = 1211,
  // OnObjRemovePacketByKey 0x87C4B0; named after its handler.
  kObjRemovePacketByKey = 1212,
  // OnObjRemoveListPacket 0x87C560; named after its handler.
  kObjRemoveListPacket = 1213,
  // OnObjRemoveAllPacket 0x87C0B0; named after its handler.
  kObjRemoveAllPacket = 1214,
  // CFieldAttackObj::OnSetAttack 0x87A200; named after its handler.
  kSetAttack = 1216,
  // CFieldAttackObj::OnResultBoard 0x878DB0; named after its handler.
  kResultBoard = 1217,
  // CFieldAttackObj::OnResultGetOff 0x877A70; named after its handler.
  kResultGetOff = 1218,
  // CFieldAttackObjPool::OnObjPacket -> sub_87A220 0x87A220; meaning unknown.
  kUnknownField1219 = 1219,
  // CFieldAttackObjPool::OnPacket -> sub_87C940 0x87C940; meaning unknown.
  kUnknownField1221 = 1221,
  // loc_782AF0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1222 = 1222,
  // loc_782AF0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1223 = 1223,
  // loc_782AF0 -> virtual dword_1E27A88->vtable+0x58; meaning unknown.
  kUnknown1224 = 1224,
  // CField::OnPacket -> sub_5871D0 0x5871D0; meaning unknown.
  kUnknownField1226 = 1226,
  // CField::OnPacket -> sub_5873F0 0x5873F0; meaning unknown.
  kUnknownField1227 = 1227,
  // CField::OnPacket -> sub_587420 0x587420; meaning unknown.
  kUnknownField1228 = 1228,
  // CField::OnPacket -> sub_584650 0x584650; meaning unknown.
  kUnknownField1229 = 1229,
  // CField::OnPacket -> sub_585CB0 0x585CB0; meaning unknown.
  kUnknownField1230 = 1230,
  // CMonsterFarm::OnPacket -> sub_B1C830 0xB1C830; meaning unknown.
  kUnknownMonster1246 = 1246,
  // CMonsterFarm::OnPacket -> sub_B23540 0xB23540; meaning unknown.
  kUnknownMonster1247 = 1247,
  // CMonsterFarm::OnObjectInteract 0xB2AB80; named after its handler.
  kMonsterObjectInteract = 1248,
  // CMonsterFarm::OnConsumeObject 0xB302E0; named after its handler.
  kMonsterConsumeObject = 1249,
  // CMonsterFarm::OnResultDictionary 0xB2BA40; KMST LP_ResultDictionary.
  kResultDictionary = 1250,
  // CMonsterFarm::OnUpdateBuyObject 0xB301A0; named after its handler.
  kMonsterUpdateBuyObject = 1251,
  // CMonsterFarm::OnUpdateSelObject 0xB30060; named after its handler.
  kMonsterUpdateSelObject = 1252,
  // sub_B1C870 0xB1C870; KMST LP_FarmMonsterCombineResult (order).
  kFarmMonsterCombineResult = 1253,
  // sub_B1C8C0 0xB1C8C0; KMST LP_FarmMonsterSearchResult (order).
  kFarmMonsterSearchResult = 1254,
  // sub_B20640 0xB20640; KMST LP_RequestFarmVisitResult (order).
  kRequestFarmVisitResult = 1255,
  // sub_B23570 0xB23570; KMST LP_UpdateNewsfeed (order).
  kUpdateNewsfeed = 1256,
  // CMonsterFarm::OnUpdateDictionary 0xB2BAD0; KMST LP_UpdateDictionary.
  kUpdateDictionary = 1257,
  // CMonsterFarm::OnAutoHarvestResult 0xB205D0; v176 FARM_AUTO_HARVEST_RESULT.
  kFarmAutoHarvestResult = 1258,
  // sub_B20540 0xB20540; v176 FARM_SOUL_RECHARGE_RESULT (order).
  kFarmSoulRechargeResult = 1259,
  // CFarmUser::OnSetFarmUser 0x77FC20; KMST LP_SetFarmUser (same handler).
  kSetFarmUser = 1262,
  // CFarmUser::OnSetFarmInventory 0x77C540; KMST LP_SetFarmInventory.
  kSetFarmInventory = 1263,
  // sub_77EBF0 0x77EBF0; KMST LP_SetFarmQuestAll (order).
  kSetFarmQuestAll = 1264,
  // CFarmUser::OnQuestMessage 0x77FED0; v176 FARM_QUEST_MESSAGE (order).
  kFarmQuestMessage = 1265,
  // CFarmUser::OnPacket -> sub_778CF0 0x778CF0; KMST LP_NoticeMessage (order).
  kNoticeMessage = 1266,
  // CFarmUser::OnUpdateMonsterList 0x77D6F0; KMST LP_UpdateMonsterList.
  kUpdateMonsterList = 1267,
  // CFarmUser::OnUpdateFarmDeco 0x776420; KMST LP_UpdateFarmDeco.
  kUpdateFarmDeco = 1268,
  // CFarmUser::OnUpdateFarmPoint 0x776490; KMST LP_UpdateFarmPoint.
  kUpdateFarmPoint = 1269,
  // CFarmUser::OnUpdateFarmCash 0x776500; KMST LP_UpdateFarmCash.
  kUpdateFarmCash = 1270,
  // CFarmUser::OnUpdateFarmTheme 0x776570; KMST LP_UpdateFarmTheme.
  kUpdateFarmTheme = 1271,
  // CFarmUser::OnUpdateFarmMonsterSlot 0x776590; KMST LP_UpdateFarmMonsterSlot.
  kUpdateFarmMonsterSlot = 1272,
  // sub_776600 0x776600; KMST LP_UpdateFarmMonsterLockerSlot (order).
  kUpdateFarmMonsterLockerSlot = 1273,
  // CFarmUser::OnUpdateFarmExp 0x777770; KMST LP_UpdateFarmExp (same handler).
  kUpdateFarmExp = 1274,
  // sub_777710 0x777710; KMST LP_ResultCheckFarmName (order).
  kResultCheckFarmName = 1275,
  // sub_7776B0 0x7776B0; KMST LP_ResultCheckFarmNameByConsume (order).
  kResultCheckFarmNameByConsume = 1276,
  // sub_7781B0 0x7781B0; KMST LP_ResultCompleteQuest (order).
  kResultCompleteQuest = 1277,
  // CFarmUser::OnResultGetUserPhoto 0x776630; v176 FARM_RESULT_GET_USER_PHOTO.
  kFarmResultGetUserPhoto = 1278,
  // CFarmUser::OnResultUpdetePhoto 0x77CDD0; v176 FARM_RESULT_UPDATE_PHOTO.
  kFarmResultUpdatePhoto = 1279,
  // 0x777630; KMST LP_ResultRefillDailyQuest (same handler).
  kResultRefillDailyQuest = 1280,
  // CFarmUser::OnSendFarmGift 0x778080; KMST LP_SendFarmGift (same handler).
  kSendFarmGift = 1281,
  // CFarmUser::OnPacket -> sub_780450 0x780450; KMST LP_SendFriendList (order).
  kSendFriendList = 1282,
  // CFarmUser::OnFriendOnlineReflesh 0x776380; v176 FARM_ONLINE_REFRESH.
  kFarmOnlineRefresh = 1283,
  // sub_777540 0x777540; KMST LP_ResultAddFriend (order).
  kResultAddFriend = 1284,
  // sub_777820 0x777820; KMST LP_ResultSendNotice (order).
  kResultSendNotice = 1285,
  // CFarmUser::OnResultLoadMainLog 0x780980; KMST LP_ResultLoadMainLog.
  kResultLoadMainLog = 1286,
  // sub_777460 0x777460; KMST LP_ResultAddBlackList (order).
  kResultAddBlackList = 1287,
  // CFarmUser::OnResultFarmUserInfoUI 0x77D5E0; KMST LP_ResultFarmUserInfoUI.
  kResultFarmUserInfoUI = 1288,
  // sub_77F2A0 0x77F2A0; v176 FARM_SET_GUEST_OWNER_INFO (order).
  kFarmSetGuestOwnerInfo = 1289,
  // CFarmUser::OnPacket -> sub_778F10 0x778F10; v176 FARM_WHISPER (order).
  kFarmWhisper = 1290,
  // sub_778D80 0x778D80; v176 FARM_GROUP_MESSAGE (order).
  kFarmGroupMessage = 1291,
  // sub_77AC40 0x77AC40; v176 FARM_BROADCAST_MSG (order).
  kFarmBroadcastMsg = 1292,
  // OnResultNewList 0x74EE60; v176 FARM_NEW_LIST_RESULT (order).
  kFarmNewListResult = 1293,
  // CFarmUser::OnFarmSetInGameInfo 0x776060; v176 FARM_SET_IN_GAME_INFO.
  kFarmSetInGameInfo = 1294,
  // CFarmUser::OnFarmForcedShopOpen 0x7769F0; v176 FARM_FORCED_SHOP_OPEN.
  kFarmForcedShopOpen = 1295,
  // sub_779710 0x779710; v176 FARM_REQUEST_SET_IN_GAME_INFO (order).
  kFarmRequestSetInGameInfo = 1296,
  // 0x779990; KMST LP_InGameFriendRequestResult (same handler).
  kInGameFriendRequestResult = 1298,
  // sub_77D830 0x77D830; KMST LP_InGameFriendEventNotice (order).
  kInGameFriendEventNotice = 1299,
  // 0x777BF0; KMST LP_FarmWorldWhisperResult (same handler).
  kFarmWorldWhisperResult = 1300,
  // CFarmUser::OnPacket -> sub_773EA0 0x773EA0; v176 FARM_TOTAL_INFO (order).
  kFarmTotalInfo = 1301,
  // CFarmMonsterPool::OnInsert 0x75C930; KMST LP_FarmMonsterInsert.
  kFarmMonsterInsert = 1304,
  // CFarmMonsterPool::OnUpdate 0x75DE00; KMST LP_FarmMonsterUpdate.
  kFarmMonsterUpdate = 1305,
  // CFarmMonsterPool::OnUpdateMy 0x75DED0; KMST LP_FarmMonsterUpdateMy.
  kFarmMonsterUpdateMy = 1306,
  // OnSetNameResult 0x75CB60; KMST LP_FarmMonsterSetNameResult (same handler).
  kFarmMonsterSetNameResult = 1307,
  // CFarmMonsterPool::OnCareResult 0x75D050; KMST LP_FarmMonsterCareResult.
  kFarmMonsterCareResult = 1308,
  // CFarmMonsterPool::OnPlayResult 0x75D3D0; KMST LP_FarmMonsterPlayResult.
  kFarmMonsterPlayResult = 1309,
  // OnReleaseResult 0x75A020; KMST LP_FarmMonsterReleaseResult (same handler).
  kFarmMonsterReleaseResult = 1310,
  // CFarmMonsterPool::OnLockerResult 0x758AC0; KMST LP_FarmMonsterLockerResult.
  kFarmMonsterLockerResult = 1311,
  // CFarmMonsterPool::OnLifeExtendResult 0x75CD40; named after its handler.
  kFarmLifeExtendResult = 1312,
  // CField::OnPacket -> sub_788B20 0x788B20; meaning unknown.
  kUnknownField1315 = 1315,
  // CField::OnPacket -> sub_13FE130 0x13FE130; meaning unknown.
  kUnknownField1316 = 1316,
  // sub_823B70 -> sub_8237C0 0x8237C0; meaning unknown.
  kUnknown1317 = 1317,
  // sub_7F56C0 -> sub_7F42D0 0x7F42D0; meaning unknown.
  kUnknown1318 = 1318,
  // sub_7F56C0 -> sub_7F5520 0x7F5520; meaning unknown.
  kUnknown1319 = 1319,
  // CField::OnPacket -> sub_784C30 0x784C30; meaning unknown.
  kUnknownField1320 = 1320,
  // CField::OnPacket -> sub_782AD0 0x782AD0; meaning unknown.
  kUnknownField1321 = 1321,
};

}  // namespace opcode

constexpr bool IsKnown(opcode::Client opcode) {
  return static_cast<int32_t>(opcode) >= 0 &&
         static_cast<int32_t>(opcode) <= 0xFFFF;
}

constexpr bool IsKnown(opcode::Server opcode) {
  return static_cast<int32_t>(opcode) >= 0 &&
         static_cast<int32_t>(opcode) <= 0xFFFF;
}

[[nodiscard]] std::string_view OpcodeName(opcode::Client opcode);
[[nodiscard]] std::string_view OpcodeName(opcode::Server opcode);

}  // namespace lonems::net

#endif  // LONEMS_NET_OPCODES_H_
