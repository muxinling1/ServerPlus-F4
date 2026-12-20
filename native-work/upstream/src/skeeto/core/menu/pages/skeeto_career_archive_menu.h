#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

#include "platform/skeeto_career.h"
enum class CareerArchiveSection : unsigned char {
	Overview,
	Team,
	Weapons,
	SurvivorsAndModes,
	Invalid,
};
static constexpr CareerArchiveSection kCareerArchiveSections[] = {
	CareerArchiveSection::Overview,
	CareerArchiveSection::Team,
	CareerArchiveSection::Weapons,
	CareerArchiveSection::SurvivorsAndModes,
};
static constexpr int CareerArchiveSectionCount() {
	return static_cast<int>(sizeof(kCareerArchiveSections) / sizeof(kCareerArchiveSections[0]));
}
static_assert(CareerArchiveSectionCount() == 4, "career archive pages must stay aligned with the renderer");
static_assert(kCareerArchiveSections[0] == CareerArchiveSection::Overview
	&& kCareerArchiveSections[1] == CareerArchiveSection::Team
	&& kCareerArchiveSections[2] == CareerArchiveSection::Weapons
	&& kCareerArchiveSections[3] == CareerArchiveSection::SurvivorsAndModes,
	"career archive section order must match its displayed page order");
inline CareerArchiveSection CareerArchiveSectionAt(int subpage) {
	return subpage >= 0 && subpage < CareerArchiveSectionCount()
		? kCareerArchiveSections[subpage] : CareerArchiveSection::Invalid;
}


bool CareerArchiveMenuKey(int digit);

template <class Line, class Rule, class Footer, class PageNav>
void CareerArchiveMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cSection) {
	if (g_menuPage != kMenuPageCareerArchive) return;
	wchar_t buf[192]{};

	const int subN = MenuPageSubCount(kMenuPageCareerArchive);
	const CareerArchiveSection section = CareerArchiveSectionAt(g_menuSub);
	swprintf_s(buf, 192, UiText(UiId::CareerArchivePageTitle, L"L4D2生涯档案 (%d/%d)  v%s"),
		g_menuSub + 1, subN, SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	const wchar_t* stateText = UiText(UiId::Text_e34615bc, L"尚未读取");
	COLORREF stateColor = cMuted;
	if (g_careerArchive.state == 1) {
		stateText = UiText(UiId::Text_454beed5, L"Steam 生涯数据暂不可用");
		stateColor = RGB(255, 190, 80);
	} else if (g_careerArchive.state == 2) {
		stateText = UiText(UiId::Text_b626cd8f, L"已读取部分数据");
		stateColor = RGB(255, 205, 80);
	} else if (g_careerArchive.state == 3) {
		stateText = UiText(UiId::Text_ac72d30b, L"已读取 Steam 生涯档案");
		stateColor = RGB(80, 230, 145);
	}
	line(48, stateColor, stateText);
	line(70, cMuted, UiText(UiId::Text_45cf3212, L"只读访问 Steam 已缓存的 L4D2 统计，不修改、不上传数据"));
	wchar_t value[64]{};
	auto careerRow = [&](int rowY, COLORREF color, const wchar_t* label, const wchar_t* rowValue) {
		MenuNoteBottom(rowY + 27);
		MenuNoteTextDesign(24, label);
		MenuNoteTextDesign(390, rowValue);
		if (g_menuLayoutDry) return;
		const int x0 = MenuSx(14), x1 = MenuSx(MenuFrameDesignW() - 14);
		const int y0 = MenuSy(rowY - 4), y1 = MenuSy(rowY + 24);
		SurfColor(8, 12, 18, 88);
		SurfFill(x0, y0, x1, y1);
		SurfColor(GetRValue(color), GetGValue(color), GetBValue(color), 210);
		SurfFill(x0, y0, MenuSx(18), y1);
		SurfText(MenuSx(24), MenuSy(rowY), cText, label);
		SurfText(MenuSx(390), MenuSy(rowY), color, rowValue);
	};
	int actionY = 394;
	int noteY = 420;
	if (section == CareerArchiveSection::Overview) {
		line(104, cSection, UiText(UiId::Text_98334c06, L"—— CAREER OVERVIEW  生涯概览 ——"));
		CareerFormatDuration(g_careerArchive.playTimeSec, value, 64);
		careerRow(138, RGB(122, 222, 255), UiText(UiId::Text_c97d1a8a, L"总游戏时长"), value);
		CareerFormatNumber(g_careerArchive.infectedKills, value, 64);
		careerRow(174, RGB(102, 232, 156), UiText(UiId::Text_ae0c8bc8, L"感染者击杀"), value);
		CareerFormatNumber(g_careerArchive.gamesPlayed, value, 64);
		careerRow(210, RGB(208, 190, 255), UiText(UiId::Text_ce1ee4ed, L"参与战役"), value);
		CareerFormatNumber(g_careerArchive.finalesFinished, value, 64);
		careerRow(246, RGB(255, 218, 108), UiText(UiId::Text_1feef661, L"完成终局"), value);
		CareerFormatRatio(g_careerArchive.finalesFinished, g_careerArchive.gamesPlayed, value, 64);
		careerRow(282, RGB(255, 178, 86), UiText(UiId::Text_a8994e5a, L"战役生还率"), value);
		CareerFormatKillsPerHour(g_careerArchive.infectedKills, g_careerArchive.playTimeSec, value, 64);
		careerRow(318, RGB(105, 215, 205), UiText(UiId::Text_d0b9efbe, L"平均每小时击杀"), value);
		line(358, RGB(255, 190, 80),
			UiText(UiId::Text_48bfa6ad, L"Steam 生涯统计未提供可验证的普感与特感分类击杀数据。"));
		line(382, cMuted, UiText(UiId::Text_9410a994, L"为避免展示推测结果，本档案不提供该项。"));
		actionY = 416;
		noteY = 442;
	} else if (section == CareerArchiveSection::Team) {
		line(104, cSection, UiText(UiId::Text_62d9c505, L"—— TEAM LEGACY  团队足迹 ——"));
		CareerFormatNumber(g_careerArchive.teamRevived, value, 64);
		careerRow(138, RGB(92, 224, 156), UiText(UiId::Text_5e3fab16, L"救起队友"), value);
		CareerFormatNumber(g_careerArchive.teamProtected, value, 64);
		careerRow(174, RGB(105, 205, 242), UiText(UiId::Text_db0ab67b, L"保护队友"), value);
		CareerFormatPair(g_careerArchive.kitsUsed, g_careerArchive.kitsShared, value, 64);
		careerRow(210, RGB(242, 106, 118), UiText(UiId::Text_53c28fef, L"急救包  使用 / 分享"), value);
		CareerFormatPair(g_careerArchive.pillsUsed, g_careerArchive.pillsShared, value, 64);
		careerRow(246, RGB(255, 220, 108), UiText(UiId::Text_e7605f38, L"止痛药  使用 / 分享"), value);
		CareerFormatPair(g_careerArchive.adrenalineUsed, g_careerArchive.adrenalineShared, value, 64);
		careerRow(282, RGB(113, 222, 178), UiText(UiId::Text_2d71d977, L"肾上腺素  使用 / 分享"), value);
		CareerFormatNumber(g_careerArchive.defibrillatorsUsed, value, 64);
		careerRow(318, RGB(202, 158, 245), UiText(UiId::Text_3459630b, L"使用电击器"), value);
		CareerFormatNumber(g_careerArchive.defibrillated, value, 64);
		careerRow(354, RGB(189, 140, 244), UiText(UiId::Text_fedfea10, L"被电击器救活"), value);
		actionY = 398;
		noteY = 424;
	} else if (section == CareerArchiveSection::Weapons) {
		line(104, cSection, UiText(UiId::Text_24752419, L"—— ARSENAL RECORDS  武器生涯 ——"));
		static const COLORREF kRankColors[6] = {
			RGB(255, 205, 92), RGB(192, 210, 224), RGB(218, 155, 105),
			RGB(110, 212, 190), RGB(118, 182, 242), RGB(190, 142, 238)
		};
		if (g_careerArchive.topWeaponCount <= 0) {
			careerRow(138, cMuted, UiText(UiId::Text_1e183ad5, L"暂无可用的武器击杀记录"), L"--");
		} else {
			for (int i = 0; i < g_careerArchive.topWeaponCount && i < 6; ++i) {
				const CareerRankValue& rank = g_careerArchive.topWeapons[i];
				wchar_t rankName[64]{};
				swprintf_s(rankName, 64, L"TOP %d   %s", i + 1, CareerWeaponName(rank.source));
				CareerStatValue stat{ true, rank.value };
				CareerFormatNumber(stat, value, 64);
				careerRow(138 + i * 36, kRankColors[i], rankName, value);
			}
		}
		line(362, cMuted, UiText(UiId::Text_d87a4767, L"排名依据 Steam 记录的累计击杀数，包含枪械、近战和投掷物"));
	} else if (section == CareerArchiveSection::SurvivorsAndModes) {
		line(98, cSection, UiText(UiId::Text_1afc5ad9, L"—— SURVIVORS  二代角色记录 ——"));
		static constexpr UiTextList<4> kSurvivorNames = {{
	{UiId::Text_1843e21d, L"Nick 使用场次"},
	{UiId::Text_5a93760f, L"Coach 使用场次"},
	{UiId::Text_515280f1, L"Ellis 使用场次"},
	{UiId::Text_c5fefc7f, L"Rochelle 使用场次"}
}};
		static const COLORREF kSurvivorColors[4] = {
			RGB(120, 215, 245), RGB(245, 190, 92), RGB(105, 225, 145), RGB(235, 118, 168)
		};
		for (int i = 0; i < 4; ++i) {
			CareerFormatNumber(g_careerArchive.survivorGames[i], value, 64);
			careerRow(128 + i * 32, kSurvivorColors[i], kSurvivorNames[i], value);
		}
		line(262, cSection, UiText(UiId::Text_7303d195, L"—— GAME MODES  模式记录 ——"));
		static constexpr UiTextList<5> kModeNames = {{
	{UiId::Text_92c3fc1d, L"写实战役"},
	{UiId::Text_6adcbc5d, L"对抗对局"},
	{UiId::Text_6778b36e, L"对抗胜场"},
	{UiId::Text_2a71013b, L"生还者回合"},
	{UiId::Text_254062f7, L"清道夫对局"}
}};
		static const COLORREF kModeColors[5] = {
			RGB(225, 205, 150), RGB(242, 118, 108), RGB(108, 222, 145),
			RGB(190, 145, 238), RGB(110, 190, 240)
		};
		for (int i = 0; i < 5; ++i) {
			CareerFormatNumber(g_careerArchive.modeGames[i], value, 64);
			careerRow(292 + i * 32, kModeColors[i], kModeNames[i], value);
		}
		actionY = 462;
		noteY = 488;
	}
	line(actionY, cText, UiText(UiId::Text_303c716f, L"[1] 刷新 Steam 生涯数据"));
	line(noteY, cMuted, UiText(UiId::Text_82a6bd73, L"若显示 --，表示 Steam 当前未返回该项数据"));
	MenuNoteBottom(noteY + 36);
	if (!g_menuLayoutDry) {
		const wchar_t* tip = g_menuSub == 0 ? UiText(UiId::Text_b825dd88, L"→ 下一页（→键）")
			: (g_menuSub == subN - 1 ? UiText(UiId::Text_465c2dbc, L"← 上一页（←键）") : UiText(UiId::Text_240b755c, L"←/→ 翻页（方向键）"));
		static unsigned long s_careerTipFont = 0;
		static int s_careerTipFontEpoch = 0;
		const unsigned long useFont = MenuOutlineTipFont(&s_careerTipFont, &s_careerTipFontEpoch);
		const int tipY = MenuSy(g_menuFrameDesignH - MenuFooterReserve() - MenuDesignLineH());
		SurfTextAt(useFont, MenuSx(14), tipY, RGB(255, 56, 56), tip);
	}
	footerNav();

}
