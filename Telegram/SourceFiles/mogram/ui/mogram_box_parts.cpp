// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
// mogram-id: 2760f29f
#include "mogram/ui/mogram_box_parts.h"
#include "mogram/appearance/mogram_appearance.h"

#include "base/call_delayed.h"
#include "ui/abstract_button.h"
#include "ui/rp_widget.h"
#include "ui/effects/animations.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"
#include "ui/style/style_core_scale.h"
#include "styles/style_layers.h"
#include "styles/style_info.h"
#include "styles/style_widgets.h"

#include <map>

namespace Mogram::BoxParts {
namespace {

[[nodiscard]] const style::owned_color &Clear() {
	static const auto result = style::owned_color(QColor(0, 0, 0, 0));
	return result;
}

[[nodiscard]] style::RoundButton Pill(const style::RoundButton &base) {
	auto result = base;
	// Mogram: размеры в C++ только через ConvertScale (design.md).
	result.width = -style::ConvertScale(30);
	result.height = style::ConvertScale(40);
	result.textTop = style::ConvertScale(10);
	result.style = st::defaultBoxButton.style;
	result.fullRadius = true;
	return result;
}

// Рисуем в сетке 40 x 24 и растягиваем под масштаб интерфейса.
constexpr auto kSwitchWidth = 40;
constexpr auto kSwitchHeight = 24;

void PaintSwitch(QPainter &p, float64 t, float64 k) {
	p.scale(k, k);
	const auto on = st::windowBgActive->c;
	const auto off = st::windowSubTextFg->c;
	const auto track = QRectF(1, 1, 38, 22);
	p.setBrush(anim::color(QColor(0, 0, 0, 0), on, t));
	p.setPen(QPen(anim::color(off, on, t), 1.6));
	p.drawRoundedRect(track, 11, 11);
	const auto size = 10. + 8. * t;
	const auto cx = 12. + 16. * t;
	p.setPen(Qt::NoPen);
	p.setBrush(anim::color(off, st::windowFgActive->c, t));
	p.drawEllipse(QPointF(cx, 12.), size / 2, size / 2);
}

struct ClassicSwitch {
	not_null<Ui::AbstractButton*> button;
	not_null<Ui::ToggleView*> view;
};

[[nodiscard]] ClassicSwitch MakeClassicSwitch(
		not_null<QWidget*> parent,
		bool checked) {
	const auto button = Ui::CreateChild<Ui::AbstractButton>(parent.get());
	const auto view = button->lifetime().make_state<Ui::ToggleView>(
		st::defaultSettingsToggle,
		checked,
		[=] { button->update(); });
	button->resize(view->getSize());
	button->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(button);
		view->paint(p, 0, 0, button->width());
	}, button->lifetime());
	return { button, view };
}

} // namespace

// Переключатель в стиле Material 3: переключатель 40x24, при включении бегунок растёт.
not_null<Ui::AbstractButton*> MakeSwitch(
		not_null<QWidget*> parent,
		bool checked,
		Fn<void(bool)> changed,
		rpl::producer<bool> active) {
	if (!Appearance::UseMaterial3()) {
		const auto [button, view] = MakeClassicSwitch(parent, checked);
		struct State {
			bool checked;
			bool active;
		};
		const auto state = button->lifetime().make_state<State>(checked, true);
		button->setPointerCursor(true);
		button->setClickedCallback([=, changed = std::move(changed)] {
			state->checked = !state->checked;
			view->setChecked(state->checked && state->active, anim::type::normal);
			changed(state->checked);
		});
		std::move(active) | rpl::on_next([=](bool value) {
			state->active = value;
			view->setChecked(state->checked && value, anim::type::normal);
		}, button->lifetime());
		return button;
	}
	struct State {
		Ui::Animations::Simple animation;
		bool checked = false;
		bool active = true;
		[[nodiscard]] bool shown() const {
			return checked && active;
		}
	};
	const auto button = Ui::CreateChild<Ui::AbstractButton>(parent.get());
	const auto state = button->lifetime().make_state<State>();
	state->checked = checked;
	button->resize(style::ConvertScale(kSwitchWidth), style::ConvertScale(kSwitchHeight));
	button->setPointerCursor(true);
	button->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(button);
		auto hq = PainterHighQualityEnabler(p);
		const auto t = state->animation.value(state->shown() ? 1. : 0.);
		PaintSwitch(p, t, button->width() / float64(kSwitchWidth));
	}, button->lifetime());
	button->setClickedCallback([=] {
		const auto was = state->shown();
		state->checked = !state->checked;
		const auto now = state->shown();
		if (was != now) {
			state->animation.start(
				[=] { button->update(); },
				was ? 1. : 0.,
				now ? 1. : 0.,
				200);
		}
		changed(state->checked);
	});
	// Выключенная система плагинов гасит тумблер, не меняя выбор пользователя.
	std::move(active) | rpl::on_next([=](bool value) {
		const auto was = state->shown();
		state->active = value;
		const auto now = state->shown();
		if (was != now) {
			state->animation.start(
				[=] { button->update(); },
				was ? 1. : 0.,
				now ? 1. : 0.,
				200);
		}
	}, button->lifetime());
	return button;
}

// Переключатель в стиле Material 3, значение приходит из реестра.
// Сам не кликается: клик обрабатывает строка.
not_null<Ui::AbstractButton*> MakeSwitch(
		not_null<QWidget*> parent,
		rpl::producer<bool> value) {
	if (!Appearance::UseMaterial3()) {
		const auto [button, view] = MakeClassicSwitch(parent, false);
		button->setAttribute(Qt::WA_TransparentForMouseEvents);
		const auto started = button->lifetime().make_state<bool>();
		std::move(value) | rpl::on_next([=](bool checked) {
			view->setChecked(
				checked,
				*started ? anim::type::normal : anim::type::instant);
			*started = true;
		}, button->lifetime());
		return button;
	}
	struct State {
		Ui::Animations::Simple animation;
		bool checked = false;
		bool started = false;
	};
	const auto button = Ui::CreateChild<Ui::AbstractButton>(parent.get());
	const auto state = button->lifetime().make_state<State>();
	button->resize(style::ConvertScale(kSwitchWidth), style::ConvertScale(kSwitchHeight));
	button->setAttribute(Qt::WA_TransparentForMouseEvents);
	button->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(button);
		auto hq = PainterHighQualityEnabler(p);
		const auto t = state->animation.value(state->checked ? 1. : 0.);
		PaintSwitch(p, t, button->width() / float64(kSwitchWidth));
	}, button->lifetime());
	std::move(value) | rpl::on_next([=](bool checked) {
		if (state->checked == checked && state->started) {
			return;
		}
		const auto first = !state->started;
		state->started = true;
		state->checked = checked;
		if (first) {
			button->update();
			return;
		}
		state->animation.start(
			[=] { button->update(); },
			checked ? 0. : 1.,
			checked ? 1. : 0.,
			200);
	}, button->lifetime());
	return button;
}

void MakePill(not_null<Ui::RpWidget*> widget, Fn<QColor()> pageBg) {
	if (!Appearance::UseMaterial3()) {
		return;
	}
	struct Corner {
		not_null<Ui::RpWidget*> widget;
		bool right;
		bool bottom;
	};
	struct State {
		std::vector<Corner> corners;
		int radius = 1;
	};
	const auto state = widget->lifetime().make_state<State>();
	for (const auto right : { false, true }) {
		for (const auto bottom : { false, true }) {
			const auto corner = Ui::CreateChild<Ui::RpWidget>(widget.get());
			corner->setAttribute(Qt::WA_TransparentForMouseEvents);
			corner->paintRequest(
			) | rpl::on_next([=] {
				auto p = QPainter(corner);
				auto hq = PainterHighQualityEnabler(p);
				const auto r = state->radius;
				auto path = QPainterPath();
				path.addRect(corner->rect());
				auto circle = QPainterPath();
				circle.addEllipse(QRectF(
					right ? -r : 0,
					bottom ? -r : 0,
					2 * r,
					2 * r));
				p.fillPath(path.subtracted(circle), pageBg());
			}, corner->lifetime());
			state->corners.push_back({ corner, right, bottom });
		}
	}
	widget->sizeValue(
	) | rpl::on_next([=](QSize size) {
		const auto r = std::max(1, std::min(size.width(), size.height()) / 2);
		state->radius = r;
		for (const auto &corner : state->corners) {
			corner.widget->resize(r, r);
			corner.widget->move(
				corner.right ? size.width() - r : 0,
				corner.bottom ? size.height() - r : 0);
			corner.widget->update();
			corner.widget->raise();
		}
	}, widget->lifetime());
}


not_null<Ui::RpWidget*> AddHeaderRow(not_null<Ui::VerticalLayout*> layout) {
	const auto padding = style::ConvertScale(10);
	const auto header = layout->add(
		object_ptr<Ui::RpWidget>(layout),
		QMargins(padding, padding, padding, padding));
	header->resize(
		header->width(),
		std::max(style::ConvertScale(40), style::ConvertScale(kRoundSize)));
	return header;
}

not_null<Ui::AbstractButton*> MakeRoundButton(
		not_null<QWidget*> parent,
		RoundIcon icon,
		Fn<void()> callback) {
	if (!Appearance::UseMaterial3()) {
		static const auto compact = [](const style::IconButton &base) {
			auto result = base;
			const auto size = style::ConvertScale(kRoundSize);
			result.width = size;
			result.height = size;
			result.iconPosition = QPoint(-1, -1);
			result.rippleAreaPosition = QPoint();
			result.rippleAreaSize = size;
			return result;
		};
		static const auto close = compact(st::boxTitleClose);
		static const auto back = compact(st::backButton);
		static const auto menu = compact(st::boxTitleMenu);
		static const auto search = compact(st::infoTopBarSearch);
		const auto &st = (icon == RoundIcon::Close)
			? close
			: (icon == RoundIcon::Back)
			? back
			: (icon == RoundIcon::Menu)
			? menu
			: search;
		const auto button = Ui::CreateChild<Ui::IconButton>(parent.get(), st);
		button->setClickedCallback(std::move(callback));
		return button;
	}
	const auto button = Ui::CreateChild<Ui::AbstractButton>(parent.get());
	button->resize(style::ConvertScale(kRoundSize), style::ConvertScale(kRoundSize));
	button->setPointerCursor(true);
	button->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(button);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBg);
		p.drawEllipse(button->rect());
		// Значок нарисован в сетке 48 x 48.
		p.scale(button->width() / 48., button->width() / 48.);
		if (icon == RoundIcon::Menu) {
			p.setBrush(st::windowFg);
			for (const auto y : { 17., 24., 31. }) {
				p.drawEllipse(QPointF(24., y), 2.2, 2.2);
			}
			return;
		}
		auto pen = QPen(st::windowFg->c, 2.2);
		pen.setCapStyle(Qt::RoundCap);
		pen.setJoinStyle(Qt::RoundJoin);
		p.setPen(pen);
		p.setBrush(Qt::NoBrush);
		if (icon == RoundIcon::Search) {
			p.drawEllipse(QPointF(22.5, 22.5), 7.5, 7.5);
			p.drawLine(QPointF(28, 28), QPointF(34, 34));
			return;
		}
		if (icon == RoundIcon::Back) {
			p.drawLine(QPointF(27, 16), QPointF(19, 24));
			p.drawLine(QPointF(19, 24), QPointF(27, 32));
		} else {
			p.drawLine(QPointF(17, 17), QPointF(31, 31));
			p.drawLine(QPointF(31, 17), QPointF(17, 31));
		}
	}, button->lifetime());
	button->setClickedCallback(std::move(callback));
	return button;
}

void StyleCustomBox(not_null<Ui::GenericBox*> box, int materialRadius) {
	static const auto boxStyle = [] {
		auto result = st::defaultBox;
		result.buttonPadding = style::margins();
		result.buttonHeight = 0;
		if (Appearance::UseMaterial3()) {
			result.bg = Clear().color();
		}
		return result;
	}();
	box->setStyle(boxStyle);
	if (Appearance::UseMaterial3()) {
		box->paintOn([=](QPainter &p) {
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(st::boxBg);
			const auto radius = style::ConvertScale(materialRadius);
			p.drawRoundedRect(box->rect(), radius, radius);
		});
	}
	box->setNoContentMargin(true);
}

void RoundLayer(not_null<Ui::BoxContent*> box) {
	if (!Appearance::UseMaterial3()) {
		return;
	}
	const auto apply = [=] {
		if (const auto layer = box->parentWidget()) {
			layer->setProperty("mog-radius", style::ConvertScale(kBoxRadius));
			layer->update();
		}
	};
	apply();
	base::call_delayed(0, box, apply);
}

int SurfaceRadius(int materialRadius) {
	return Appearance::UseMaterial3() ? style::ConvertScale(materialRadius) : st::boxRadius;
}

int CardRadius() {
	return SurfaceRadius(kCardRadius);
}

void PaintCard(QPainter &p, QRect rect) {
	auto hq = PainterHighQualityEnabler(p);
	const auto radius = std::min(CardRadius(), rect.height() / 2);
	p.setPen(Qt::NoPen);
	p.setBrush(st::windowBg);
	p.drawRoundedRect(rect, radius, radius);
}

const style::Box &PillButtonsBox() {
	if (!Appearance::UseMaterial3()) {
		return st::defaultBox;
	}
	static const auto result = [] {
		auto result = st::defaultBox;
		result.buttonPadding = style::margins(style::ConvertScale(8), style::ConvertScale(8), style::ConvertScale(14), style::ConvertScale(14));
		result.buttonHeight = style::ConvertScale(40);
		result.button = PillLight();
		return result;
	}();
	return result;
}

const style::RoundButton &PillActive() {
	if (!Appearance::UseMaterial3()) {
		return st::defaultActiveButton;
	}
	static const auto result = Pill(st::defaultActiveButton);
	return result;
}

const style::RoundButton &PillLight() {
	if (!Appearance::UseMaterial3()) {
		return st::defaultBoxButton;
	}
	static const auto result = [] {
		auto result = Pill(st::defaultBoxButton);
		result.textBg = st::windowBg;
		result.textBgOver = st::windowBgOver;
		return result;
	}();
	return result;
}

const style::RoundButton &PillAttention() {
	if (!Appearance::UseMaterial3()) {
		return st::attentionBoxButton;
	}
	static const auto result = [] {
		auto result = Pill(st::attentionBoxButton);
		result.textBg = st::attentionButtonBgOver;
		result.textBgOver = st::attentionButtonBgRipple;
		return result;
	}();
	return result;
}

const style::InputField &CardField(const style::InputField &base) {
	if (!Appearance::UseMaterial3()) {
		return base;
	}
	static auto cache = std::map<
		const style::InputField*,
		std::unique_ptr<style::InputField>>();
	auto &result = cache[&base];
	if (!result) {
		result = std::make_unique<style::InputField>(base);
		result->textBg = Clear().color();
		result->textBgActive = Clear().color();
		result->textMargins = style::margins(style::ConvertScale(16), style::ConvertScale(12), style::ConvertScale(44), style::ConvertScale(12));
		result->placeholderMargins = style::margins();
		result->placeholderFgActive = st::windowSubTextFg;
		result->placeholderScale = 0.;
		result->placeholderShift = 0;
		result->placeholderFont = st::normalFont;
		result->border = 0;
		result->borderActive = 0;
		result->heightMin = style::ConvertScale(44);
	}
	return *result;
}

} // namespace Mogram::BoxParts
