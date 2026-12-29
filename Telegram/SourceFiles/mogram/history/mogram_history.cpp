// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
// mogram-id: f5cc9893
// Mogram: история сообщений, реализация (снимки, реестр настроек, хранилища).
#include "mogram/history/mogram_history.h"
#include "mogram/lang/mogram_lang.h"

#include "mogram/settings/mogram_settings.h"

#include "base/unixtime.h"
#include "base/timer.h"
#include "mtproto/sender.h"
#include <deque>
#include "core/click_handler_types.h"
#include "data/data_channel.h"
#include "data/data_media_types.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "core/file_location.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "history/history_item_helpers.h"
#include "history/view/history_view_element.h"
#include "main/main_session.h"
#include "settings.h"
#include "window/window_session_controller.h"

#include <crl/crl_on_main.h>
#include <crl/crl_async.h>

#include <QtCore/QDir>
#include <QtCore/QFile>

#include <algorithm>

namespace Mogram::History {
namespace {

[[nodiscard]] QString U(const char *text) {
	return QString::fromUtf8(text);
}

struct Stores {
	base::flat_map<not_null<Main::Session*>, std::unique_ptr<Store>> map;
};

[[nodiscard]] Stores &AllStores() {
	static auto result = Stores();
	return result;
}

[[nodiscard]] Limits CurrentLimits() {
	return Limits{
		.days = Settings::Int(u"history.keep_days"_q),
		.megabytes = Settings::Int(u"history.keep_mb"_q),
		.perChat = Settings::Int(u"history.keep_per_chat"_q),
	};
}

[[nodiscard]] bool Eligible(not_null<HistoryItem*> item, Kind kind) {
	const auto key = (kind == Kind::Deleted)
		? u"history.save_deleted"_q
		: u"history.save_edited"_q;
	if (!Settings::Bool(key)) {
		return false;
	} else if (item->isService()
		|| item->isLocal()
		|| item->isEmpty()
		|| !item->isRegular()) {
		return false;
	}
	const auto peer = item->history()->peer;
	if (!Settings::Bool(u"history.save_for_bots"_q)) {
		if (const auto user = peer->asUser()) {
			if (user->isBot()) {
				return false;
			}
		}
	}
	return true;
}

// Недавнее медиа сообщений: нужно, чтобы показать фото и голосовые после удаления.
struct MediaMemory {
	base::flat_map<FullMsgId, QByteArray> map;
	std::deque<FullMsgId> order;
};

[[nodiscard]] MediaMemory &MediaMem() {
	static auto result = MediaMemory();
	return result;
}

[[nodiscard]] Snapshot MakeSnapshot(not_null<HistoryItem*> item, Kind kind) {
	auto result = Snapshot();
	result.peer = item->history()->peer->id.value;
	result.topic = item->topicRootId().bare;
	result.id = item->id.bare;
	result.kind = kind;
	result.date = item->date();
	result.event = base::unixtime::now();
	result.from = item->from()->id.value;
	result.text = item->originalText().text;
	if (const auto reply = item->Get<HistoryMessageReply>()) {
		result.replyTo = reply->messageId().bare;
		result.replyPeer = reply->externalPeerId().value;
	}
	if (item->media()) {
		result.media = item->notificationText().text;
		{
			auto &mem = MediaMem().map;
			const auto i = mem.find(item->fullId());
			if (i != end(mem)) {
				result.tl = i->second;
			}
		}
	}
	return result;
}

void RememberMediaImpl(FullMsgId id, QByteArray tl) {
	if (!Settings::Bool(u"history.save_deleted"_q)) {
		return;
	}
	auto &mem = MediaMem();
	if (mem.map.emplace(id, std::move(tl)).second) {
		mem.order.push_back(id);
		while (mem.order.size() > 1000) {
			mem.map.remove(mem.order.front());
			mem.order.pop_front();
		}
	}
}

// Призраки удалённых сообщений.
struct GhostHistory {
	int64 loadedFrom = 0;
	bool loaded = false;
	bool loading = false;
	bool relinkScheduled = false;
	base::flat_set<int64> created; // Исходные id, повторно не создаём.
	base::flat_map<int64, HistoryItem*> byOrigin; // Для ответов на призраков.
};

struct GhostSession {
	base::flat_map<not_null<::History*>, GhostHistory> histories;
	base::flat_set<not_null<HistoryItem*>> items;
	base::flat_map<not_null<HistoryItem*>, int64> origin;
	rpl::lifetime lifetime;
};

[[nodiscard]] base::flat_map<
	not_null<Main::Session*>,
	std::unique_ptr<GhostSession>> &AllGhosts() {
	static auto result = base::flat_map<
		not_null<Main::Session*>,
		std::unique_ptr<GhostSession>>();
	return result;
}

[[nodiscard]] GhostSession *GhostsIfExist(not_null<Main::Session*> session) {
	auto &map = AllGhosts();
	const auto i = map.find(session);
	return (i != end(map)) ? i->second.get() : nullptr;
}

[[nodiscard]] GhostSession &GhostsFor(not_null<Main::Session*> session) {
	auto &map = AllGhosts();
	const auto i = map.find(session);
	if (i != end(map)) {
		return *i->second;
	}
	auto created = std::make_unique<GhostSession>();
	const auto raw = created.get();
	map.emplace(session, std::move(created));
	session->data().itemRemoved(
	) | rpl::on_next([=](not_null<const HistoryItem*> item) {
		raw->items.remove(const_cast<HistoryItem*>(item.get()));
		const auto original = raw->origin.find(const_cast<HistoryItem*>(item.get()));
		if (original != end(raw->origin)) {
			const auto state = raw->histories.find(item->history());
			if (state != end(raw->histories)) {
				state->second.byOrigin.remove(original->second);
			}
			raw->origin.erase(original);
		}
	}, raw->lifetime);
	session->lifetime().add([=] {
		AllGhosts().erase(session);
	});
	return *raw;
}

[[nodiscard]] bool GhostsEnabled() {
	return Settings::Bool(u"history.save_deleted"_q)
		&& Settings::Bool(u"history.show_ghosts"_q);
}

[[nodiscard]] bool GhostPeerAllowed(not_null<PeerData*> peer) {
	return !peer->isForum() && !peer->isMonoforum();
}

[[nodiscard]] QString GhostText(const Snapshot &row, bool hasMedia) {
	auto body = row.text;
	if (!hasMedia && !row.media.isEmpty() && row.media != row.text) {
		body = body.isEmpty()
			? (u"["_q + row.media + u"]"_q)
			: (u"["_q + row.media + u"]\n"_q + body);
	}
	if (body.isEmpty() && !hasMedia) {
		body = QString::fromUtf8(Mogram::Lang::Tr("[пусто]"));
	}
	return body;
}

// Файлы голосовых и кружков удалённых сообщений: копия лежит рядом с базой.
[[nodiscard]] QString SavedFilePath(
		not_null<Main::Session*> session,
		uint64 peer,
		int64 messageId,
		not_null<DocumentData*> document) {
	return cWorkingDir()
		+ u"tdata/mogram/%1/files/%2/%3_%4.%5"_q.arg(
			session->uniqueId()).arg(peer).arg(messageId).arg(document->id).arg(
			document->isVoiceMessage() ? u"ogg"_q : u"mp4"_q);
}

[[nodiscard]] bool SavableDocument(not_null<DocumentData*> document) {
	if (!document->isVoiceMessage() && !document->isVideoMessage()) {
		return false;
	}
	const auto limit = int64(Settings::Int(u"history.save_files_mb"_q))
		* 1024 * 1024;
	return !limit || document->size <= limit;
}

// Берёт только то, что клиент уже скачал: лишних загрузок нет.
void SaveFiles(not_null<HistoryItem*> item) {
	if (!Settings::Bool(u"history.save_files"_q) || !item->media()) {
		return;
	}
	const auto document = item->media()->document();
	if (!document || !SavableDocument(document)) {
		return;
	}
	const auto target = SavedFilePath(
		&item->history()->session(),
		item->history()->peer->id.value,
		item->id.bare,
		document);
	if (QFile::exists(target)) {
		return;
	}
	const auto view = document->createMediaView();
	auto bytes = view->loaded() ? view->bytes() : QByteArray();
	const auto source = bytes.isEmpty()
		? document->filepath(true)
		: QString();
	if (bytes.isEmpty() && source.isEmpty()) {
		return;
	}
	crl::async([=, bytes = std::move(bytes)] {
		QDir().mkpath(QFileInfo(target).absolutePath());
		if (!bytes.isEmpty()) {
			auto file = QFile(target);
			if (file.open(QIODevice::WriteOnly)) {
				file.write(bytes);
			}
		} else {
			QFile::copy(source, target);
		}
	});
}

void RestoreFiles(
		not_null<Main::Session*> session,
		not_null<HistoryItem*> ghost,
		const Snapshot &row) {
	if (!ghost->media()) {
		return;
	}
	if (const auto document = ghost->media()->document()) {
		if (SavableDocument(document)) {
			const auto path = SavedFilePath(
				session,
				row.peer,
				row.id,
				document);
			if (QFile::exists(path)) {
				document->setLocation(Core::FileLocation(path));
			}
		}
	}
}


// Ответы на удалённое сообщение теряли цитату (оставался один ник):
// переводим их на призрака удалённого.
void RelinkReplies(
		not_null<::History*> history,
		const base::flat_map<int64, HistoryItem*> &byOrigin) {
	if (byOrigin.empty()) {
		return;
	}
	for (const auto &block : history->blocks) {
		for (const auto &element : block->messages) {
			const auto item = element->data();
			item->restoreGhostReply();
			const auto reply = item->Get<HistoryMessageReply>();
			if (!reply
				|| reply->externalPeerId()
				|| !IsServerMsgId(reply->messageId())) {
				continue;
			}
			const auto i = byOrigin.find(reply->messageId().bare);
			if (i != end(byOrigin) && i->second != item) {
				reply->setInLogReplyTo(item, i->second);
				history->owner().requestItemResize(item);
			}
		}
	}
}

// Создаёт призраков и один раз вставляет их в блоки по дате.
void CreateGhosts(
		not_null<Main::Session*> session,
		std::vector<Snapshot> rows,
		bool relink = true) {
	if (!GhostsEnabled()) {
		return;
	}
	auto &ghosts = GhostsFor(session);
	auto touched = base::flat_set<not_null<::History*>>();
	auto made = std::vector<not_null<HistoryItem*>>();
	for (const auto &row : rows) {
		if (row.kind != Kind::Deleted || row.topic > 1) {
			continue;
		}
		const auto history = session->data().historyLoaded(PeerId(row.peer));
		if (!qEnvironmentVariableIsEmpty("MOGRAM_DEBUG_CMD")) {
			fprintf(stderr, "ROW peer=%llu id=%lld hist=%d topic=%lld\n", (unsigned long long)row.peer, (long long)row.id, history != nullptr, (long long)row.topic);
		}
		if (!history || !GhostPeerAllowed(history->peer)) {
			continue;
		}
		auto &state = ghosts.histories[history];
		if (!state.created.emplace(row.id).second) {
			continue;
		}
		auto fields = HistoryItemCommonFields{
			.id = session->data().nextLocalMessageId(),
			.flags = (MessageFlag::Local | MessageFlag::HasFromId),
			.from = PeerId(row.from),
			.date = row.date,
		};
		if (row.from == session->userPeerId().value) {
			fields.flags |= MessageFlag::Outgoing;
		}
		if (row.replyTo) {
			const auto target = row.replyPeer
				? PeerId(row.replyPeer)
				: history->peer->id;
			auto replyId = MsgId(row.replyTo);
			// Ответ на уже удалённое: ведём на его призрака, если он есть.
			if (target == history->peer->id) {
				const auto j = state.byOrigin.find(row.replyTo);
				if (j != end(state.byOrigin) && ghosts.items.contains(j->second)) {
					replyId = j->second->id;
				}
			}
			fields.replyTo.messageId = FullMsgId(target, replyId);
			if (row.topic > 1) {
				fields.replyTo.topicRootId = MsgId(row.topic);
			}
		}
		const auto channel = history->peer->asChannel();
		if (channel && channel->isBroadcast()) {
			fields.flags |= MessageFlag::Post;
		}
		auto media = MTPMessageMedia(MTP_messageMediaEmpty());
		auto hasMedia = false;
		if (!row.tl.isEmpty()) {
			auto from = reinterpret_cast<const mtpPrime*>(
				row.tl.constData());
			const auto till = from + row.tl.size() / int(sizeof(mtpPrime));
			auto parsed = MTPMessageMedia();
			if (parsed.read(from, till)) {
				media = std::move(parsed);
				hasMedia = true;
			}
		}
		const auto item = history->makeMessage(
			std::move(fields),
			TextWithEntities{ GhostText(row, hasMedia) },
			media);
		ghosts.items.emplace(item);
		ghosts.origin.emplace(item, row.id);
		RestoreFiles(session, item, row);
		state.byOrigin.emplace(row.id, item);
		made.push_back(item);
		touched.emplace(history);
	}
	for (const auto &history : touched) {
		history->checkLocalMessages();
	}
	if (relink) {
		for (const auto &row : rows) {
			if (const auto history = session->data().historyLoaded(PeerId(row.peer))) {
				touched.emplace(history);
			}
		}
		for (const auto &history : touched) {
			RelinkReplies(history, ghosts.histories[history].byOrigin);
		}
	}
	if (!qEnvironmentVariableIsEmpty("MOGRAM_DEBUG_CMD")) {
		for (const auto &item : made) {
			const auto h = item->history();
			fprintf(stderr, "GHOST id=%lld date=%d view=%d top=%d bottom=%d empty=%d\n", (long long)item->id.bare, item->date(), item->mainView() != nullptr, h->loadedAtTop(), h->loadedAtBottom(), h->isEmpty());
		}
		fprintf(stderr, "CREATE rows=%d made=%d\n", int(rows.size()), int(made.size()));
	}
	for (const auto &item : made) {
		if (item->mainView()) {
			session->data().requestItemResize(item);
		}
	}
}

// Восстановление больших страниц не должно занимать главный поток целиком.
struct GhostQueue {
	struct Page {
		base::weak_ptr<Main::Session> session;
		std::vector<Snapshot> rows;
		size_t offset = 0;
	};
	std::deque<Page> pending;
	base::Timer timer;
};

[[nodiscard]] GhostQueue &GhostPages() {
	static auto result = new GhostQueue();
	return *result;
}

void ProcessGhostPages() {
	auto &queue = GhostPages();
	if (queue.pending.empty()) {
		return;
	}
	// Mogram: finish queue bookkeeping before creating items. Callbacks
	// can clear the queue synchronously when the user changes settings.
	auto &page = queue.pending.front();
	const auto session = page.session.get();
	if (session && GhostsEnabled()) {
		const auto end = std::min(page.offset + size_t(24), page.rows.size());
		auto rows = std::vector<Snapshot>();
		rows.reserve(end - page.offset);
		while (page.offset != end) {
			rows.push_back(std::move(page.rows[page.offset++]));
		}
		const auto last = (end == page.rows.size());
		if (last) queue.pending.pop_front();
		CreateGhosts(session, std::move(rows), last);
	} else {
		queue.pending.pop_front();
	}
	if (!queue.pending.empty() && !queue.timer.isActive()) {
		queue.timer.callOnce(10);
	}
}

void QueueGhostPage(not_null<Main::Session*> session, std::vector<Snapshot> rows) {
	if (rows.empty()) {
		return;
	}
	auto &queue = GhostPages();
	queue.pending.push_back({ base::make_weak(session), std::move(rows) });
	if (!queue.timer.isActive()) {
		queue.timer.setCallback(ProcessGhostPages);
		queue.timer.callOnce(1);
	}
}

void DestroyAllGhosts() {
	GhostPages().timer.cancel();
	GhostPages().pending.clear();
	for (const auto &[session, ghosts] : AllGhosts()) {
		auto list = std::vector<not_null<HistoryItem*>>(
			ghosts->items.begin(),
			ghosts->items.end());
		ghosts->items.clear();
		for (auto &[history, state] : ghosts->histories) {
			state.loaded = false;
			state.created.clear();
		}
		if (list.empty()) {
			continue;
		}
		session->data().notifyItemsAboutToBeDestroyed(list);
		for (const auto &item : list) {
			item->destroy();
		}
	}
}

void RepaintAllGhosts() {
	for (const auto &[session, ghosts] : AllGhosts()) {
		for (const auto &item : ghosts->items) {
			session->data().requestItemRepaint(item);
		}
	}
}

void StartGhostSettings() {
	static auto lifetime = rpl::lifetime();
	rpl::combine(
		Settings::BoolValue(u"history.save_deleted"_q),
		Settings::BoolValue(u"history.show_ghosts"_q)
	) | rpl::on_next([](bool save, bool show) {
		if (!save || !show) {
			DestroyAllGhosts();
		}
	}, lifetime);
	Settings::BoolValue(
		u"history.dim_deleted"_q
	) | rpl::skip(1) | rpl::on_next([] {
		RepaintAllGhosts();
	}, lifetime);
}

} // namespace

bool KeepSelfDestruct() {
	return Settings::Bool(u"history.keep_ttl"_q);
}

bool WantsMediaTl() {
	return Settings::Bool(u"history.save_deleted"_q);
}

void RememberMedia(FullMsgId id, QByteArray tl) {
	RememberMediaImpl(id, std::move(tl));
}

void RegisterSettings() {
	const auto section = U(Mogram::Lang::Tr("История и фильтры"));
	const auto note = U(Mogram::Lang::Tr("Когда собеседник удаляет или правит сообщение, у вас остаётся копия. Копии лежат только на этом компьютере и никуда не отправляются."));
	const auto add = [&](Settings::Entry entry) {
		entry.section = section;
		entry.category = u"chats"_q;
		entry.sectionIcon = u"history"_q;
		entry.sectionNote = note;
		Settings::Register(std::move(entry));
	};
	add({
		.key = u"history.save_deleted"_q,
		.title = U(Mogram::Lang::Tr("Сохранять удалённые сообщения")),
		.description = U(Mogram::Lang::Tr("Если собеседник удалил сообщение, вы всё равно сможете его увидеть. Учитывайте приватность: сохраняются и чужие сообщения.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = false,
		.icon = u"trash"_q,
		.example = U(Mogram::Lang::Tr("Собеседник удалил → у вас осталось")),
	});
	add({
		.key = u"history.show_ghosts"_q,
		.title = U(Mogram::Lang::Tr("Показывать удалённые в чате")),
		.description = U(Mogram::Lang::Tr("Удалённое сообщение остаётся в переписке с меткой.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = true,
		.dependsOn = u"history.save_deleted"_q,
		.icon = u"trash"_q,
	});
	add({
		.key = u"history.dim_deleted"_q,
		.title = U(Mogram::Lang::Tr("Делать удалённые полупрозрачными")),
		.description = U(Mogram::Lang::Tr("Так их легко отличить от обычных.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = true,
		.dependsOn = u"history.show_ghosts"_q,
		.icon = u"trash"_q,
	});
	add({
		.key = u"history.keep_ttl"_q,
		.title = U(Mogram::Lang::Tr("Не терять самоуничтожающиеся сообщения")),
		.description = U(Mogram::Lang::Tr("Голосовые, кружки, фото и видео с таймером открываются на ПК как обычные и сохраняются у вас.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = true,
		.icon = u"history"_q,
	});
	add({
		.key = u"history.save_files"_q,
		.title = U(Mogram::Lang::Tr("Сохранять голосовые и кружки")),
		.description = U(Mogram::Lang::Tr("При удалении копируется то, что клиент уже скачал, лишних загрузок нет. Удалённое голосовое проигрывается из копии.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = true,
		.dependsOn = u"history.save_deleted"_q,
		.icon = u"history"_q,
	});
	add({
		.key = u"history.save_files_mb"_q,
		.title = U(Mogram::Lang::Tr("Предел размера файла (МБ)")),
		.description = U(Mogram::Lang::Tr("Файлы больше не сохраняются. 0 значит без предела.")),
		.kind = Settings::Kind::Int,
		.defaultValue = 20,
		.minValue = 0,
		.maxValue = 2000,
		.dependsOn = u"history.save_files"_q,
		.icon = u"storage"_q,
	});
	add({
		.key = u"history.save_edited"_q,
		.title = U(Mogram::Lang::Tr("Сохранять прошлые версии правок")),
		.description = U(Mogram::Lang::Tr("Если сообщение отредактировали, старый текст останется у вас.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = false,
		.icon = u"edit"_q,
	});
	add({
		.key = u"history.save_for_bots"_q,
		.title = U(Mogram::Lang::Tr("Сохранять и в чатах с ботами")),
		.description = U(Mogram::Lang::Tr("По умолчанию переписка с ботами не сохраняется.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = false,
		.icon = u"bot"_q,
	});
	add({
		.key = u"history.filters_enabled"_q,
		.title = U(Mogram::Lang::Tr("Фильтры сообщений")),
		.description = U(Mogram::Lang::Tr("Скрывает сообщения, подходящие под ваши шаблоны (регулярные выражения).")),
		.kind = Settings::Kind::Bool,
		.defaultValue = false,
		.icon = u"filter"_q,
	});
	add({
		.key = u"history.hide_blocked"_q,
		.title = U(Mogram::Lang::Tr("Прятать заблокированных везде")),
		.description = U(Mogram::Lang::Tr("Сообщения людей из чёрного списка не показываются в чатах.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = false,
		.icon = u"block"_q,
	});
	add({
		.key = u"history.mark"_q,
		.title = U(Mogram::Lang::Tr("Значок у удалённого")),
		.description = U(Mogram::Lang::Tr("Ставится рядом со временем удалённого сообщения, чтобы его было видно в переписке.")),
		.kind = Settings::Kind::String,
		.defaultValue = QString::fromUtf8("🗑"),
		.icon = u"trash"_q,
	});
	add({
		.key = u"history.keep_days"_q,
		.title = U(Mogram::Lang::Tr("Сколько дней хранить копии")),
		.description = U(Mogram::Lang::Tr("Более старые копии стираются. 0 значит хранить без ограничения по времени.")),
		.kind = Settings::Kind::Int,
		.defaultValue = 0,
		.minValue = 0,
		.maxValue = 3650,
		.icon = u"calendar"_q,
	});
	add({
		.key = u"history.keep_mb"_q,
		.title = U(Mogram::Lang::Tr("Сколько места занять (МБ)")),
		.description = U(Mogram::Lang::Tr("Предел для одного аккаунта, 0 значит без предела. При переполнении удаляются самые старые копии.")),
		.kind = Settings::Kind::Int,
		.defaultValue = 0,
		.minValue = 0,
		.maxValue = 4096,
		.icon = u"storage"_q,
	});
	add({
		.key = u"history.keep_per_chat"_q,
		.title = U(Mogram::Lang::Tr("Сколько копий на один чат")),
		.description = U(Mogram::Lang::Tr("Чтобы один шумный чат не занял всё место. 0 значит без ограничения.")),
		.kind = Settings::Kind::Int,
		.defaultValue = 0,
		.minValue = 0,
		.maxValue = 100000,
		.icon = u"chats"_q,
	});
	StartFilterSettings();
	StartGhostSettings();
}

Store &StoreFor(not_null<Main::Session*> session) {
	auto &map = AllStores().map;
	const auto i = map.find(session);
	if (i != end(map)) {
		return *i->second;
	}
	const auto dir = cWorkingDir()
		+ u"tdata/mogram/%1/"_q.arg(session->uniqueId());
	QDir().mkpath(dir);
	auto store = std::make_unique<Store>(dir + u"history.sqlite"_q);
	store->setLimitsProvider(CurrentLimits);
	const auto raw = store.get();
	map.emplace(session, std::move(store));
	// Сессия закрывается: писатель дописывает очередь и закрывает базу.
	session->lifetime().add([=] {
		AllStores().map.erase(session);
	});
	return *raw;
}

std::vector<not_null<HistoryItem*>> RetainedItems(not_null<::History*> history) {
	auto result = std::vector<not_null<HistoryItem*>>();
	const auto ghosts = GhostsIfExist(&history->session());
	if (!ghosts || !GhostPeerAllowed(history->peer)) {
		return result;
	}
	const auto state = ghosts->histories.find(history);
	if (state != end(ghosts->histories)) {
		for (const auto &[id, item] : state->second.byOrigin) {
			if (!item->isLocal() && !item->mainView()) {
				result.push_back(item);
			}
		}
	}
	return result;
}

bool OnServerDeleted(not_null<HistoryItem*> item) {
	if (IsGhost(item)) {
		return true;
	}
	if (!Eligible(item, Kind::Deleted)) {
		return false;
	}
	const auto history = item->history();
	const auto session = &history->session();
	SaveFiles(item);
	StoreFor(session).push(MakeSnapshot(item, Kind::Deleted));
	if (!GhostsEnabled()) {
		return false;
	}

	auto &ghosts = GhostsFor(session);
	auto &state = ghosts.histories[history];
	const auto id = item->id;
	state.created.emplace(id.bare);
	state.byOrigin.emplace(id.bare, item);
	ghosts.items.emplace(item);
	ghosts.origin.emplace(item, id.bare);
	item->retainAfterServerDeletion();
	if (!state.relinkScheduled) {
		state.relinkScheduled = true;
		const auto peer = history->peer->id;
		crl::on_main(base::make_weak(session), [=] {
			const auto loaded = session->data().historyLoaded(peer);
			const auto ghosts = GhostsIfExist(session);
			if (!loaded || !ghosts) {
				return;
			}
			const auto i = ghosts->histories.find(loaded);
			if (i != end(ghosts->histories)) {
				i->second.relinkScheduled = false;
				RelinkReplies(loaded, i->second.byOrigin);
			}
		});
	}
	return true;
}

namespace {

// Журнал заполняется не сразу, а порциями по таймеру: пачка из тысяч
// сообщений при открытии чата не нагружает главный поток.
struct SeenQueue {
	std::deque<std::pair<base::weak_ptr<Main::Session>, FullMsgId>> pending;
	base::flat_set<std::pair<uint64, FullMsgId>> recent; // Ключ: сессия + id.
	std::deque<std::pair<uint64, FullMsgId>> recentOrder;
	base::Timer timer;
};

[[nodiscard]] SeenQueue &Seen() {
	static auto result = new SeenQueue(); // Таймер не должен жить дольше Qt.
	return *result;
}

constexpr auto kSeenChunk = 150;
constexpr auto kSeenRecent = 5000;

void JournalNow(not_null<HistoryItem*> item, bool replace) {
	if ((!Eligible(item, Kind::Deleted)
		&& !(replace && Eligible(item, Kind::Edited)))
		|| !IsServerMsgId(item->id)) {
		return;
	}
	StoreFor(&item->history()->session()).journal(
		MakeSnapshot(item, Kind::Deleted),
		replace);
}

void ProcessSeen() {
	auto &queue = Seen();
	for (auto i = 0; i != kSeenChunk && !queue.pending.empty(); ++i) {
		const auto [weak, id] = queue.pending.front();
		queue.pending.pop_front();
		if (const auto session = weak.get()) {
			if (const auto item = session->data().message(id)) {
				JournalNow(item, false);
			}
		}
	}
	if (!queue.pending.empty()) {
		queue.timer.callOnce(50);
	}
}

} // namespace

void OnSeen(not_null<HistoryItem*> item) {
	if (!Settings::Bool(u"history.save_deleted"_q)
		|| item->isLocal()
		|| !IsServerMsgId(item->id)) {
		return;
	}
	auto &queue = Seen();
	const auto id = item->fullId();
	const auto key = std::make_pair(
		item->history()->session().uniqueId(),
		id);
	if (!queue.recent.emplace(key).second) {
		return;
	}
	queue.recentOrder.push_back(key);
	if (queue.recentOrder.size() > kSeenRecent) {
		queue.recent.remove(queue.recentOrder.front());
		queue.recentOrder.pop_front();
	}
	queue.pending.emplace_back(
		base::make_weak(&item->history()->session()),
		id);
	if (!queue.timer.isActive()) {
		queue.timer.setCallback(ProcessSeen);
		queue.timer.callOnce(300);
	}
}

void OnServerDeletedIds(
		not_null<Main::Session*> session,
		PeerId peer,
		std::vector<int64> ids) {
	if (ids.empty() || !Settings::Bool(u"history.save_deleted"_q)) {
		return;
	}
	const auto weak = base::make_weak(session);
	StoreFor(session).claimDeleted(
		peer.value,
		std::move(ids),
		[=](std::vector<Snapshot> rows) {
			if (const auto strong = weak.get()) {
				std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
					return a.id < b.id;
				});
				CreateGhosts(strong, std::move(rows));
			}
		});
}

void OnBeforeEdit(
		not_null<HistoryItem*> item,
		const QString &newText,
		TimeId newEditDate) {
	if (!Eligible(item, Kind::Edited)) {
		return;
	}
	const auto edited = item->Get<HistoryMessageEdited>();
	const auto oldEditDate = edited ? edited->date : TimeId(0);
	if (newText == item->originalText().text
		&& newEditDate == oldEditDate) {
		return;
	}
	StoreFor(&item->history()->session()).push(
		MakeSnapshot(item, Kind::Edited));
	// Правка применится сразу после вызова: журнал обновляем уже с новым текстом.
	const auto id = item->fullId();
	const auto weak = base::make_weak(&item->history()->session());
	crl::on_main(weak, [=] {
		if (const auto strong = weak.get()) {
			if (const auto now = strong->data().message(id)) {
				JournalNow(now, true);
			}
		}
	});
}

} // namespace Mogram::History

namespace Mogram::History {

bool IsGhost(not_null<const HistoryItem*> item) {
	const auto ghosts = GhostsIfExist(&item->history()->session());
	return ghosts
		&& ghosts->items.contains(const_cast<HistoryItem*>(item.get()));
}

HistoryItem *FindGhost(not_null<Main::Session*> session, FullMsgId original) {
	const auto history = session->data().historyLoaded(original.peer);
	const auto ghosts = GhostsIfExist(session);
	if (!history || !ghosts) {
		return nullptr;
	}
	const auto state = ghosts->histories.find(history);
	if (state == end(ghosts->histories)) {
		return nullptr;
	}
	const auto item = state->second.byOrigin.find(original.msg.bare);
	return (item != end(state->second.byOrigin)) ? item->second : nullptr;
}

namespace {

const auto kGhostReplyFragment = u"#moka-reply-v1="_q;

} // namespace

QString GhostReplyLink(not_null<HistoryItem*> target) {
	const auto from = target->from();
	const auto username = from->username();
	const auto profile = !username.isEmpty()
		? (u"https://t.me/"_q + username)
		: from->isUser()
		? (u"tg://user?id="_q + QString::number(peerToUser(from->id).bare))
		: u"https://moka.wtf/"_q;
	auto id = target->id.bare;
	if (const auto ghosts = GhostsIfExist(&target->history()->session())) {
		const auto original = ghosts->origin.find(target);
		if (original != ghosts->origin.end()) {
			id = original->second;
		}
	}
	return profile + kGhostReplyFragment
		+ QString::number(id) + u'.'
		+ QString::number(from->id.value) + u'.'
		+ QString::number(target->date());
}

HistoryItem *UnpackGhostReply(not_null<HistoryItem*> item, TextWithEntities &text) {
	const auto marker = ranges::find_if(text.entities, [](const EntityInText &entity) {
		return entity.type() == EntityType::CustomUrl
			&& entity.offset() == 0
			&& entity.data().contains(kGhostReplyFragment);
	});
	if (marker == text.entities.end()) {
		return nullptr;
	}
	const auto block = ranges::find_if(text.entities, [](const EntityInText &entity) {
		return entity.type() == EntityType::Blockquote && entity.offset() == 0;
	});
	if (block == text.entities.end() || marker->length() <= 0
		|| marker->length() >= block->length()
		|| block->length() >= text.text.size() - 1
		|| text.text[marker->length()] != u'\n'
		|| text.text[block->length()] != u'\n') {
		return nullptr;
	}
	const auto url = marker->data();
	if (!url.startsWith(u"https://t.me/"_q)
		&& !url.startsWith(u"tg://user?id="_q)
		&& !url.startsWith(u"https://moka.wtf/"_q)) {
		return nullptr;
	}
	const auto parts = url.sliced(url.lastIndexOf(kGhostReplyFragment)
		+ kGhostReplyFragment.size()).split(u'.');
	if (parts.size() != 3) {
		return nullptr;
	}
	bool idOk = false, authorOk = false, dateOk = false;
	const auto id = parts[0].toLongLong(&idOk);
	const auto author = parts[1].toULongLong(&authorOk);
	const auto date = parts[2].toInt(&dateOk);
	if (!idOk || !authorOk || !dateOk || !id || !author || date <= 0) {
		return nullptr;
	}
	const auto history = item->history();
	const auto ghosts = GhostsIfExist(&history->session());
	if (!ghosts) {
		return nullptr;
	}
	const auto state = ghosts->histories.find(history);
	if (state == end(ghosts->histories)) {
		return nullptr;
	}
	const auto quoteStart = marker->length() + 1;
	const auto quote = QStringView(text.text).sliced(
		quoteStart, block->length() - quoteStart).trimmed();
	const auto matches = [&](not_null<HistoryItem*> target) {
		if (target == item || target->from()->id.value != author || target->date() != date) {
			return false;
		}
		const auto &original = target->originalText().text;
		return !quote.isEmpty() && (original.isEmpty()
			? QStringView(target->notificationText().text).contains(quote)
			: QStringView(original).contains(quote));
	};
	auto result = static_cast<HistoryItem*>(nullptr);
	// Channel IDs are shared. In private chats and basic groups, message IDs
	// may differ between accounts, so require a unique content match there.
	const auto exact = state->second.byOrigin.find(id);
	if (history->peer->isChannel() && exact != end(state->second.byOrigin)
		&& matches(exact->second)) {
		result = exact->second;
	} else {
		for (const auto &[_, target] : state->second.byOrigin) {
			if (matches(target)) {
				if (result) {
					return nullptr;
				}
				result = target;
			}
		}
	}
	if (!result) {
		return nullptr;
	}
	const auto skip = block->length() + 1;
	text.text.remove(0, skip);
	for (auto &entity : text.entities) {
		entity.shiftLeft(skip);
	}
	text.entities.erase(
		std::remove_if(text.entities.begin(), text.entities.end(), [](const EntityInText &entity) {
			return entity.length() <= 0;
		}),
		text.entities.end());
	return result;
}

void RemoveGhost(not_null<HistoryItem*> item) {
	const auto session = &item->history()->session();
	const auto ghosts = GhostsIfExist(session);
	if (!ghosts) {
		return;
	}
	const auto i = ghosts->origin.find(item);
	if (i != end(ghosts->origin)) {
		StoreFor(session).removeOne(
			item->history()->peer->id.value,
			i->second);
	}
	ghosts->items.remove(item);
	session->data().notifyItemsAboutToBeDestroyed({ item });
	item->destroy();
}

bool GhostDimmed(not_null<const HistoryItem*> item) {
	return IsGhost(item) && Settings::Bool(u"history.dim_deleted"_q);
}

void OnChatShown(not_null<::History*> history) {
	const auto peer = history->peer;
	if (!qEnvironmentVariableIsEmpty("MOGRAM_DEBUG_CMD")) {
		fprintf(stderr, "SHOWN peer=%llu empty=%d top=%d min=%lld ghosts=%d\n", (unsigned long long)peer->id.value, history->isEmpty(), history->loadedAtTop(), (long long)history->minMsgId().bare, GhostsEnabled());
	}
	const auto session = &history->session();
	if (Settings::Bool(u"history.save_edited"_q)) {
		StoreFor(session).ensureRevisionsLoaded(peer->id.value);
	}
	if (!GhostsEnabled()
		|| !GhostPeerAllowed(peer)
		|| history->isEmpty()) {
		return;
	}
	const auto from = history->loadedAtTop()
		? int64(0)
		: history->minMsgId().bare;
	if (!history->loadedAtTop() && !from) {
		return;
	}
	auto &state = GhostsFor(session).histories[history];
	if (state.loading || (state.loaded && from >= state.loadedFrom)) {
		return;
	}
	state.loading = true;
	const auto weak = base::make_weak(session);
	const auto peerId = peer->id;
	StoreFor(session).loadPage(PageQuery{
		.peer = peerId.value,
		.kind = Kind::Deleted,
		.minId = from ? from : 1,
		.limit = 3000,
	}, [=](std::vector<Snapshot> rows) {
		const auto strong = weak.get();
		if (!strong) {
			return;
		}
		const auto owner = strong;
		if (!qEnvironmentVariableIsEmpty("MOGRAM_DEBUG_CMD")) {
			fprintf(stderr, "ROWS %d\n", int(rows.size()));
		}
		if (const auto h = owner->data().historyLoaded(peerId)) {
			auto &now = GhostsFor(owner).histories[h];
			now.loading = false;
			now.loaded = true;
			now.loadedFrom = from;
		} else {
			// Mogram: the chat was unloaded while the page was in flight.
			return;
		}
		std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
			return a.id < b.id;
		});
		QueueGhostPage(owner, std::move(rows));
	});
}

bool HasRevisions(not_null<const HistoryItem*> item) {
	return Settings::Bool(u"history.save_edited"_q)
		&& item->isRegular()
		&& StoreFor(&item->history()->session()).hasRevisions(
			item->fullId());
}

ClickHandlerPtr RevisionsLink(not_null<HistoryItem*> item) {
	if (!HasRevisions(item)) {
		return nullptr;
	}
	static auto cache = base::flat_map<FullMsgId, ClickHandlerPtr>();
	const auto id = item->fullId();
	const auto i = cache.find(id);
	if (i != end(cache)) {
		return i->second;
	} else if (cache.size() > 256) {
		cache.clear();
	}
	const auto peerId = item->history()->peer->id.value;
	const auto msgId = item->id.bare;
	auto link = std::make_shared<LambdaClickHandler>([=](ClickContext context) {
		const auto my = context.other.value<ClickHandlerContext>();
		if (const auto controller = my.sessionWindow.get()) {
			ShowRevisionsBox(controller, peerId, msgId);
		}
	});
	cache.emplace(id, link);
	return link;
}

void ShowRevisions(
		not_null<Window::SessionController*> controller,
		not_null<HistoryItem*> item) {
	ShowRevisionsBox(
		controller,
		item->history()->peer->id.value,
		item->id.bare);
}

bool ShowInPeerMenu() {
	return Settings::Bool(u"history.save_deleted"_q)
		|| Settings::Bool(u"history.save_edited"_q);
}

} // namespace Mogram::History
