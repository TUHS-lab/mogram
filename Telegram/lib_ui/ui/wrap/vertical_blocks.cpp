// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/wrap/vertical_blocks.h"

#include "base/invoke_queued.h"
#include "ui/widgets/labels.h"
#include "ui/painter.h"
#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"
#include "styles/palette.h"
#include "ui/wrap/padding_wrap.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/ui_utility.h"
#include "styles/style_widgets.h"

#include <QtCore/QPointer>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

namespace Ui {
namespace {

enum class Neighbor {
	None,
	Content,
	Divider,
};

constexpr auto kCardRadius = 28;

// Mogram: секция профиля как отдельная скруглённая таблетка.
// Фон рисуется под содержимым, а углы закрывают четыре маленьких виджета
// цвета страницы: дочерние строки красят свой прямоугольник целиком.
// Радиус не больше половины высоты, чтобы низкие секции стали пилюлями.
void MakeCard(not_null<Ui::RpWidget*> card) {
	card->setProperty("mog-card", true);
	card->paintRequest(
	) | rpl::on_next([=](QRect clip) {
		auto p = QPainter(card);
		p.fillRect(clip, st::windowBg);
	}, card->lifetime());

	struct Corner {
		not_null<Ui::RpWidget*> widget;
		bool right;
		bool bottom;
	};
	struct State {
		std::vector<Corner> corners;
		int radius = kCardRadius;
		bool raiseScheduled = false;
	};
	const auto state = card->lifetime().make_state<State>();
	for (const auto right : { false, true }) {
		for (const auto bottom : { false, true }) {
			const auto corner = Ui::CreateChild<Ui::RpWidget>(card.get());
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
				p.fillPath(path.subtracted(circle), st::dialogsBg);
			}, corner->lifetime());
			state->corners.push_back({ corner, right, bottom });
		}
	}
	const auto sync = [=] {
		const auto size = card->size();
		const auto r = std::max(1, std::min(
			kCardRadius,
			std::min(size.width(), size.height()) / 2));
		state->radius = r;
		for (const auto &corner : state->corners) {
			corner.widget->resize(r, r);
			corner.widget->move(
				corner.right ? size.width() - r : 0,
				corner.bottom ? size.height() - r : 0);
			corner.widget->show();
			corner.widget->update();
			corner.widget->raise();
		}
	};
	// Строки секции создаются заново (например, после выхода из режима
	// редактирования) и оказываются выше углов, а размер может прийти
	// раньше показа: пересчитываем углы при любом таком событии.
	card->events(
	) | rpl::filter([](not_null<QEvent*> e) {
		const auto type = e->type();
		return (type == QEvent::Show) || (type == QEvent::Resize);
	}) | rpl::on_next([=](not_null<QEvent*>) {
		sync();
	}, card->lifetime());
	card->events(
	) | rpl::filter([](not_null<QEvent*> e) {
		const auto type = e->type();
		return (type == QEvent::ChildAdded)
			|| (type == QEvent::LayoutRequest);
	}) | rpl::on_next([=](not_null<QEvent*>) {
		// Углы поднимаем сразу, а не в следующем цикле: иначе новая строка
		// на кадр перекрывает их, и на углах карточки мелькают серые квадраты.
		for (const auto &corner : state->corners) {
			corner.widget->raise();
		}
		if (state->raiseScheduled) {
			return;
		}
		state->raiseScheduled = true;
		Ui::PostponeCall(card, [=] {
			state->raiseScheduled = false;
			sync();
		});
	}, card->lifetime());
	sync();
}

// Mogram: поля вокруг карточки; у пустой секции нет и полей.
class CardHolder final : public PaddingWrap<RpWidget> {
public:
	using PaddingWrap<RpWidget>::PaddingWrap;

protected:
	int resizeGetHeight(int newWidth) override {
		const auto result = PaddingWrap<RpWidget>::resizeGetHeight(newWidth);
		return (wrapped()->height() > 0) ? result : 0;
	}

};

class Divider final : public RpWidget {
public:
	Divider(QWidget *parent, int skip, bool text, bool cards);

	[[nodiscard]] FlatLabel *label() const;
	bool setNeighbors(Neighbor above, Neighbor below);

	QAccessible::Role accessibilityRole() override;

protected:
	int resizeGetHeight(int newWidth) override;
	void paintEvent(QPaintEvent *e) override;

private:
	[[nodiscard]] int topSkip() const;
	[[nodiscard]] int bottomSkip() const;

	const style::DividerBar &_st;
	const int _skip = 0;
	const bool _cards = false; // Mogram
	object_ptr<FlatLabel> _label = { nullptr };
	Neighbor _above = Neighbor::Content;
	Neighbor _below = Neighbor::Content;
	bool _resizing = false;

};

Divider::Divider(QWidget *parent, int skip, bool text, bool cards)
: RpWidget(parent)
, _st(st::defaultDividerLabel.bar)
, _skip(skip)
, _cards(cards) {
	if (text) {
		// Mogram: подпись под карточкой по центру.
		static const auto centered = [] {
			auto result = st::defaultDividerLabel.label;
			result.align = style::al_top;
			return result;
		}();
		_label.create(this, cards ? centered : st::defaultDividerLabel.label);
		_label->heightValue() | rpl::on_next([=] {
			if (!_resizing) {
				resizeToWidth(widthNoMargins());
			}
		}, _label->lifetime());
	}
	resizeToWidth(widthNoMargins());
}

FlatLabel *Divider::label() const {
	return _label.data();
}

bool Divider::setNeighbors(Neighbor above, Neighbor below) {
	if (_above == above && _below == below) {
		return false;
	}
	_above = above;
	_below = below;
	resizeToWidth(widthNoMargins());
	update();
	return true;
}

QAccessible::Role Divider::accessibilityRole() {
	return _label
		? RpWidget::accessibilityRole()
		: QAccessible::Role::Separator;
}

int Divider::topSkip() const {
	return (_above == Neighbor::Content) ? _skip : 0;
}

int Divider::bottomSkip() const {
	return (_below == Neighbor::Content) ? _skip : 0;
}

int Divider::resizeGetHeight(int newWidth) {
	// Mogram: между карточками только зазор, под подписью обычный отступ.
	if (_cards) {
		if (!_label) {
			return style::ConvertScale(1);
		}
		const auto side = style::ConvertScale(26);
		const auto top = style::ConvertScale(8);
		_resizing = true;
		_label->resizeToWidth(newWidth - 2 * side);
		_resizing = false;
		_label->moveToLeft(side, top, newWidth);
		return top + _label->height() + style::ConvertScale(22);
	}
	const auto top = topSkip();
	if (!_label) {
		return top + st::boxDividerHeight + bottomSkip();
	}
	const auto &padding = st::defaultBoxDividerLabelPadding;
	_resizing = true;
	_label->resizeToWidth(newWidth - padding.left() - padding.right());
	_resizing = false;
	_label->moveToLeft(padding.left(), top + padding.top(), newWidth);
	return top
		+ padding.top()
		+ _label->height()
		+ ((_below == Neighbor::Divider) ? padding.top() : padding.bottom())
		+ bottomSkip();
}

void Divider::paintEvent(QPaintEvent *e) {
	if (_cards) {
		return; // Mogram: без серой полосы.
	}
	auto p = QPainter(this);

	const auto top = topSkip();
	const auto bottom = height() - bottomSkip();
	p.fillRect(0, top, width(), bottom - top, _st.bg);
	if (_above != Neighbor::Divider) {
		_st.top.fill(p, QRect(0, top, width(), _st.top.height()));
	}
	if (_below != Neighbor::Divider) {
		_st.bottom.fill(p, QRect(
			0,
			bottom - _st.bottom.height(),
			width(),
			_st.bottom.height()));
	}
}

} // namespace

struct VerticalBlocks::State {
	enum class Kind {
		Part,
		Note,
		About,
		Separator,
	};
	struct Item {
		Kind kind = Kind::Part;
		QPointer<RpWidget> part;
		SlideWrap<RpWidget> *slide = nullptr;
		QPointer<SlideWrap<Divider>> divider;
		bool shown = true;
		bool filled = false;
		bool visible = false;
		Neighbor above = Neighbor::None;
		Neighbor below = Neighbor::None;
	};

	State(not_null<VerticalLayout*> layout, Args args);

	void addPart(Part &&part);
	int addDivider(Kind kind);
	void addText(Kind kind, Text &&text);
	[[nodiscard]] Fn<void(bool)> setter(int index, bool Item::*field);
	[[nodiscard]] bool present(const Item &item) const;
	void refresh();
	void compute();
	void apply();

	const not_null<VerticalLayout*> layout;
	const Args args;
	std::vector<Item> items;
	bool building = true;
	bool refreshing = false;
	bool refreshAgain = false;
	bool relayoutQueued = false;
};

VerticalBlocks::State::State(not_null<VerticalLayout*> layout, Args args)
: layout(layout)
, args(args) {
	InvokeQueued(layout, [=] {
		refresh();
		building = false;
	});
}

void VerticalBlocks::State::addPart(Part &&part) {
	const auto index = int(items.size());
	const auto slide = dynamic_cast<SlideWrap<RpWidget>*>(part.widget.data());
	auto raw = (RpWidget*)nullptr;
	if (args.cards) { // Mogram
		const auto inner = part.widget.data();
		MakeCard(inner);
		// Разные секции дают разные внешние поля, выравниваем ширину.
		const auto side = style::ConvertScale(11) + inner->getMargins().left();
		raw = layout->add(
			object_ptr<CardHolder>(
				layout,
				std::move(part.widget),
				QMargins(side, 0, side, style::ConvertScale(12))),
			QMargins(),
			style::al_justify);
	} else {
		raw = layout->add(std::move(part.widget));
	}
	items.push_back({ .kind = Kind::Part, .part = raw, .slide = slide });
	if (slide) {
		slide->toggledValue() | rpl::on_next([=] {
			refresh();
		}, raw->lifetime());
	}
	if (part.shown) {
		std::move(
			part.shown
		) | rpl::on_next(setter(index, &Item::shown), raw->lifetime());
	}
	raw->heightValue() | rpl::map([](int height) {
		return (height > 0);
	}) | rpl::distinct_until_changed() | rpl::on_next([=] {
		refresh();
	}, raw->lifetime());
}

int VerticalBlocks::State::addDivider(Kind kind) {
	const auto text = (kind != Kind::Separator);
	const auto wrap = layout->add(object_ptr<SlideWrap<Divider>>(
		layout,
		object_ptr<Divider>(layout, args.skip, text, args.cards)));
	if (args.duration) {
		wrap->setDuration(*args.duration);
	}
	wrap->hide(anim::type::instant);
	items.push_back({ .kind = kind, .divider = wrap });
	return int(items.size()) - 1;
}

void VerticalBlocks::State::addText(Kind kind, Text &&text) {
	const auto index = addDivider(kind);
	const auto wrap = items[index].divider;
	const auto label = wrap->entity()->label();
	if (text.setup) {
		text.setup(label);
	}
	std::move(
		text.text
	) | rpl::on_next([=](const TextWithEntities &value) {
		const auto filled = !value.empty();
		if (filled) {
			label->setMarkedText(value);
		}
		setter(index, &Item::filled)(filled);
	}, wrap->lifetime());
	if (text.shown) {
		std::move(
			text.shown
		) | rpl::on_next(setter(index, &Item::shown), wrap->lifetime());
	}
	refresh();
}

Fn<void(bool)> VerticalBlocks::State::setter(int index, bool Item::*field) {
	return [=](bool value) {
		if (items[index].*field != value) {
			items[index].*field = value;
			refresh();
		}
	};
}

// Resize events of hidden widgets are postponed, so heights are read here.
bool VerticalBlocks::State::present(const Item &item) const {
	if (!item.shown) {
		return false;
	} else if (item.kind != Kind::Part) {
		return item.filled;
	}
	const auto part = item.part.data();
	return part
		&& (!item.slide || item.slide->toggled())
		&& (part->height() > 0);
}

void VerticalBlocks::State::refresh() {
	if (refreshing) {
		refreshAgain = true;
		return;
	}
	refreshing = true;
	const auto guard = gsl::finally([&] { refreshing = false; });
	do {
		refreshAgain = false;
		compute();
		apply();
	} while (refreshAgain);
}

void VerticalBlocks::State::compute() {
	auto blockShown = false;
	auto last = Neighbor::None;
	auto lastText = -1;
	auto candidate = -1;
	const auto count = int(items.size());
	for (auto i = 0; i != count; ++i) {
		auto &item = items[i];
		item.visible = false;
		item.above = item.below = Neighbor::None;
		const auto shown = present(item);
		switch (item.kind) {
		case Kind::Part:
			if (!shown) {
				break;
			}
			item.visible = true;
			if (candidate >= 0) {
				auto &separator = items[candidate];
				separator.visible = true;
				separator.above = separator.below = Neighbor::Content;
				candidate = -1;
			} else if (lastText >= 0) {
				items[lastText].below = Neighbor::Content;
			}
			blockShown = true;
			last = Neighbor::Content;
			lastText = -1;
			break;
		case Kind::Note:
		case Kind::About:
			if (!shown || (item.kind == Kind::About && !blockShown)) {
				break;
			}
			item.visible = true;
			item.above = last;
			if (lastText >= 0) {
				items[lastText].below = Neighbor::Divider;
			}
			last = Neighbor::Divider;
			lastText = i;
			candidate = -1;
			break;
		case Kind::Separator:
			blockShown = false;
			if (last == Neighbor::Content && candidate < 0) {
				candidate = i;
			}
			break;
		}
	}
	if (candidate >= 0 && args.closingDivider) {
		items[candidate].visible = true;
		items[candidate].above = Neighbor::Content;
	}
}

void VerticalBlocks::State::apply() {
	const auto animated = building
		? anim::type::instant
		: anim::type::normal;
	auto changed = false;
	for (const auto &item : items) {
		const auto wrap = item.divider.data();
		if (!wrap) {
			continue;
		} else if (item.visible
			&& wrap->entity()->setNeighbors(item.above, item.below)) {
			SendPendingMoveResizeEvents(wrap);
		}
		if (wrap->toggled() != item.visible) {
			wrap->toggle(item.visible, animated);
			changed = true;
		}
	}
	if (!changed || relayoutQueued) {
		return;
	}
	relayoutQueued = true;
	// A toggle landing inside a layout resize pass is skipped there.
	InvokeQueued(layout, [=] {
		relayoutQueued = false;
		layout->resizeToWidth(layout->widthNoMargins());
	});
}

VerticalBlocks::VerticalBlocks(not_null<VerticalLayout*> layout, Args args)
: _state(layout->lifetime().make_state<State>(layout, args)) {
}

void VerticalBlocks::add(Part part) {
	if (part.widget) {
		_state->addPart(std::move(part));
	}
}

void VerticalBlocks::addSeparator() {
	const auto state = _state;
	const auto &items = state->items;
	if (!items.empty() && items.back().kind == State::Kind::Separator) {
		return;
	}
	state->addDivider(State::Kind::Separator);
	state->refresh();
}

void VerticalBlocks::addNote(Text text) {
	_state->addText(State::Kind::Note, std::move(text));
}

void VerticalBlocks::addAbout(Text text) {
	_state->addText(State::Kind::About, std::move(text));
	addSeparator();
}

not_null<VerticalLayout*> VerticalBlocks::layout() const {
	return _state->layout;
}

} // namespace Ui
