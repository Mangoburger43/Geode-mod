#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <cmath>

using namespace geode::prelude;

namespace {
	// ---------- Gamemodes ----------
	enum class Mode : int {
		Cube, Ship, Ball, UFO, Wave, Robot, Spider, Swing
	};

	struct ModeEntry {
		Mode mode;
		char const* name;
	};

	constexpr ModeEntry MODES[] = {
		{ Mode::Cube,   "Cube"   },
		{ Mode::Ship,   "Ship"   },
		{ Mode::Ball,   "Ball"   },
		{ Mode::UFO,    "UFO"    },
		{ Mode::Wave,   "Wave"   },
		{ Mode::Robot,  "Robot"  },
		{ Mode::Spider, "Spider" },
		{ Mode::Swing,  "Swing"  },
	};

	bool isCube(PlayerObject* p) {
		return !(p->m_isShip || p->m_isBall || p->m_isBird || p->m_isDart
			|| p->m_isRobot || p->m_isSpider || p->m_isSwing);
	}

	bool isActive(PlayerObject* p, Mode m) {
		if (!p) return false;
		switch (m) {
			case Mode::Cube:   return isCube(p);
			case Mode::Ship:   return p->m_isShip;
			case Mode::Ball:   return p->m_isBall;
			case Mode::UFO:    return p->m_isBird;
			case Mode::Wave:   return p->m_isDart;
			case Mode::Robot:  return p->m_isRobot;
			case Mode::Spider: return p->m_isSpider;
			case Mode::Swing:  return p->m_isSwing;
		}
		return false;
	}

	// Turns off whichever vehicle/mode the player is currently in (back to cube).
	void leaveCurrentMode(PlayerObject* p) {
		if (p->m_isShip)   p->toggleFlyMode(false, false);
		if (p->m_isBall)   p->toggleRollMode(false, false);
		if (p->m_isBird)   p->toggleBirdMode(false, false);
		if (p->m_isDart)   p->toggleDartMode(false, false);
		if (p->m_isRobot)  p->toggleRobotMode(false, false);
		if (p->m_isSpider) p->toggleSpiderMode(false, false);
		if (p->m_isSwing)  p->toggleSwingMode(false, false);
	}

	void enterMode(PlayerObject* p, Mode m) {
		if (!p || isActive(p, m)) return;

		leaveCurrentMode(p);

		switch (m) {
			case Mode::Cube:   break; // already cube after leaving
			case Mode::Ship:   p->toggleFlyMode(true, false);    break;
			case Mode::Ball:   p->toggleRollMode(true, false);   break;
			case Mode::UFO:    p->toggleBirdMode(true, false);   break;
			case Mode::Wave:   p->toggleDartMode(true, false);   break;
			case Mode::Robot:  p->toggleRobotMode(true, false);  break;
			case Mode::Spider: p->toggleSpiderMode(true, false); break;
			case Mode::Swing:  p->toggleSwingMode(true, false);  break;
		}
	}

	// ---------- Speed ----------
	// The values are the game's internal player speeds for each speed portal.
	struct SpeedEntry {
		char const* name;
		float value;
	};

	constexpr SpeedEntry SPEEDS[] = {
		{ "0.5x", 0.7f },
		{ "1x",   0.9f },
		{ "2x",   1.1f },
		{ "3x",   1.3f },
		{ "4x",   1.6f },
	};

	bool isSpeed(PlayerObject* p, float value) {
		return p && std::abs(p->m_playerSpeed - value) < 0.01f;
	}

	void setSpeed(PlayerObject* p, float value) {
		if (p) p->m_playerSpeed = value;
	}

	// ---------- Gravity ----------
	void setGravity(PlayerObject* p, bool flipped) {
		if (p && p->m_isUpsideDown != flipped) {
			p->flipGravity(flipped, false);
		}
	}

	// ---------- Helpers ----------
	template <class F>
	void forEachPlayer(PlayLayer* pl, F&& fn) {
		fn(pl->m_player1);
		if (pl->m_gameState.m_isDualMode) {
			fn(pl->m_player2);
		}
	}

	// Returns the PlayLayer if changes are allowed right now, otherwise nullptr.
	PlayLayer* getEditablePlayLayer() {
		auto pl = PlayLayer::get();
		if (!pl) return nullptr;

		if (Mod::get()->getSettingValue<bool>("practice-only") && !pl->m_isPracticeMode) {
			Notification::create(
				"Turn on practice mode to use this",
				NotificationIcon::Warning
			)->show();
			return nullptr;
		}
		return pl;
	}
}

class ModePopup : public Popup {
protected:
	void addLabel(char const* text, float y) {
		auto label = CCLabelBMFont::create(text, "goldFont.fnt");
		label->setScale(0.5f);
		m_mainLayer->addChildAtPosition(label, Anchor::Center, { 0.f, y });
	}

	void addButton(
		char const* text, int width, bool active, int tag,
		SEL_MenuHandler callback, CCPoint pos
	) {
		auto spr = ButtonSprite::create(
			text, width, true, "bigFont.fnt",
			active ? "GJ_button_02.png" : "GJ_button_01.png",
			30.f, 0.55f
		);
		auto btn = CCMenuItemSpriteExtra::create(spr, this, callback);
		btn->setTag(tag);
		m_buttonMenu->addChildAtPosition(btn, Anchor::Center, pos);
	}

	bool init() {
		if (!Popup::init(360.f, 240.f)) return false;

		this->setTitle("Gamemode Swapper");

		auto pl = PlayLayer::get();
		PlayerObject* p1 = pl ? pl->m_player1 : nullptr;

		// --- Gamemodes (2 rows of 4) ---
		this->addLabel("Gamemode", 84.f);
		for (size_t i = 0; i < std::size(MODES); ++i) {
			int col = static_cast<int>(i) % 4;
			int row = static_cast<int>(i) / 4;
			float x = (col - 1.5f) * 84.f;
			float y = 62.f - row * 36.f;
			this->addButton(
				MODES[i].name, 76, isActive(p1, MODES[i].mode),
				static_cast<int>(MODES[i].mode),
				menu_selector(ModePopup::onMode), { x, y }
			);
		}

		// --- Speed (1 row of 5) ---
		this->addLabel("Speed", 2.f);
		for (size_t i = 0; i < std::size(SPEEDS); ++i) {
			float x = (static_cast<int>(i) - 2.f) * 64.f;
			this->addButton(
				SPEEDS[i].name, 56, isSpeed(p1, SPEEDS[i].value),
				static_cast<int>(i),
				menu_selector(ModePopup::onSpeed), { x, -20.f }
			);
		}

		// --- Gravity (Normal / Flipped) ---
		this->addLabel("Gravity", -48.f);
		this->addButton(
			"Normal", 90, p1 && !p1->m_isUpsideDown, 0,
			menu_selector(ModePopup::onGravity), { -50.f, -70.f }
		);
		this->addButton(
			"Flipped", 90, p1 && p1->m_isUpsideDown, 1,
			menu_selector(ModePopup::onGravity), { 50.f, -70.f }
		);

		return true;
	}

	void onMode(CCObject* sender) {
		auto pl = getEditablePlayLayer();
		if (!pl) return;

		auto mode = static_cast<Mode>(static_cast<CCNode*>(sender)->getTag());
		forEachPlayer(pl, [mode](PlayerObject* p) { enterMode(p, mode); });

		this->onClose(nullptr);
	}

	void onSpeed(CCObject* sender) {
		auto pl = getEditablePlayLayer();
		if (!pl) return;

		size_t idx = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
		if (idx >= std::size(SPEEDS)) return;

		float value = SPEEDS[idx].value;
		forEachPlayer(pl, [value](PlayerObject* p) { setSpeed(p, value); });

		this->onClose(nullptr);
	}

	void onGravity(CCObject* sender) {
		auto pl = getEditablePlayLayer();
		if (!pl) return;

		bool flipped = static_cast<CCNode*>(sender)->getTag() == 1;
		forEachPlayer(pl, [flipped](PlayerObject* p) { setGravity(p, flipped); });

		this->onClose(nullptr);
	}

public:
	static ModePopup* create() {
		auto ret = new ModePopup();
		if (ret->init()) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}
};

class $modify(ModesPauseLayer, PauseLayer) {
	void customSetup() {
		PauseLayer::customSetup();

		auto winSize = CCDirector::get()->getWinSize();

		auto menu = CCMenu::create();
		menu->setID("gamemode-menu"_spr);
		menu->setPosition({ 0.f, 0.f });

		auto spr = ButtonSprite::create(
			"Modes", 60, true, "bigFont.fnt", "GJ_button_01.png", 28.f, 0.6f
		);
		auto btn = CCMenuItemSpriteExtra::create(
			spr, this, menu_selector(ModesPauseLayer::onOpenModes)
		);
		btn->setID("gamemode-button"_spr);
		// Top-right corner. Tweak these numbers to move the button.
		btn->setPosition({ winSize.width - 45.f, winSize.height - 25.f });

		menu->addChild(btn);
		this->addChild(menu, 10);
	}

	void onOpenModes(CCObject*) {
		if (auto popup = ModePopup::create()) {
			popup->show();
		}
	}
};
