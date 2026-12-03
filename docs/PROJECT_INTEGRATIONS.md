# Подключения модулей Mogram к коду Telegram

Автоматический указатель прямых `#include` по текущему рабочему дереву. Номера строк могут измениться; это не полный граф вызовов и не означает, что все файлы изучены. Локальные незакоммиченные изменения включены.

Искать обратные вызовы, регистрации и сборку отдельно.


## appearance

- `Telegram/SourceFiles/boxes/add_contact_box.cpp`: `mogram_appearance.h`:26
- `Telegram/SourceFiles/boxes/create_poll_box.cpp`: `mogram_appearance.h`:55
- `Telegram/SourceFiles/boxes/delete_messages_box.cpp`: `mogram_appearance.h`:25
- `Telegram/SourceFiles/boxes/edit_todo_list_box.cpp`: `mogram_appearance.h`:32
- `Telegram/SourceFiles/boxes/filters/edit_filter_box.cpp`: `mogram_appearance.h`:10
- `Telegram/SourceFiles/boxes/filters/edit_filter_chats_list.cpp`: `mogram_appearance.h`:18
- `Telegram/SourceFiles/boxes/gift_premium_box.cpp`: `mogram_appearance.h`:44
- `Telegram/SourceFiles/boxes/language_box.cpp`: `mogram_appearance.h`:34
- `Telegram/SourceFiles/boxes/peer_list_box.cpp`: `mogram_appearance.h`:25
- `Telegram/SourceFiles/boxes/peers/add_to_community_box.cpp`: `mogram_appearance.h`:24
- `Telegram/SourceFiles/boxes/peers/edit_peer_color_box.cpp`: `mogram_appearance.h`:50
- `Telegram/SourceFiles/boxes/peers/edit_peer_info_box.cpp`: `mogram_appearance.h`:73
- `Telegram/SourceFiles/boxes/peers/edit_peer_permissions_box.cpp`: `mogram_appearance.h`:25
- `Telegram/SourceFiles/boxes/report_messages_box.cpp`: `mogram_appearance.h`:19
- `Telegram/SourceFiles/boxes/send_files_box.cpp`: `mogram_appearance.h`:79
- `Telegram/SourceFiles/boxes/star_gift_cover_box.cpp`: `mogram_appearance.h`:24
- `Telegram/SourceFiles/boxes/stickers_box.cpp`: `mogram_appearance.h`:27
- `Telegram/SourceFiles/core/application.cpp`: `mogram_appearance.h`:13
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_appearance.h`:8
- `Telegram/SourceFiles/history/view/history_view_list_widget.cpp`: `mogram_appearance.h`:8
- `Telegram/SourceFiles/history/view/history_view_top_bar_widget.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/history/view/history_view_translate_bar.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/info_content_widget.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/info_layer_widget.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/info_wrap_widget.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/media/info_media_buttons.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/profile/info_profile_actions.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/profile/info_profile_card_button.h`: `mogram_appearance.h`:10
- `Telegram/SourceFiles/info/profile/info_profile_members.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/profile/info_profile_top_bar.cpp`: `mogram_appearance.h`:78
- `Telegram/SourceFiles/info/profile/info_profile_top_bar_action_button.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/profile/tabs/info_profile_tabs_host.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/profile/tabs/info_profile_tabs_strip.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/info/stories/info_stories_inner_widget.cpp`: `mogram_appearance.h`:32
- `Telegram/SourceFiles/settings/sections/settings_information.cpp`: `mogram_appearance.h`:9
- `Telegram/SourceFiles/settings/sections/settings_main.cpp`: `mogram_appearance.h`:105
- `Telegram/SourceFiles/settings/settings_builder.cpp`: `mogram_appearance.h`:22
- `Telegram/SourceFiles/settings/settings_common.cpp`: `mogram_appearance.h`:10
- `Telegram/SourceFiles/ui/boxes/peer_qr_box.cpp`: `mogram_appearance.h`:32
- `Telegram/SourceFiles/ui/chat/pinned_bar.cpp`: `mogram_appearance.h`:10
- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_appearance.h`:10

## asr

- `Telegram/SourceFiles/history/view/media/history_view_document.cpp`: `mogram_asr.h`:15

## avatar

- `Telegram/SourceFiles/core/application.cpp`: `mogram_avatar_shape.h`:17
- `Telegram/SourceFiles/data/data_peer.cpp`: `mogram_avatar_shape.h`:12
- `Telegram/SourceFiles/ui/userpic_view.cpp`: `mogram_avatar_shape.h`:11

## commands

- `Telegram/SourceFiles/core/application.cpp`: `mogram_commands.h`:18
- `Telegram/SourceFiles/history/history_widget.cpp`: `mogram_commands.h`:103
- `Telegram/SourceFiles/settings/sections/settings_main.cpp`: `mogram_commands.h`:11

## effects

- `Telegram/SourceFiles/boxes/delete_messages_box.cpp`: `mogram_black_hole.h`:27
- `Telegram/SourceFiles/core/application.cpp`: `mogram_effects.h`:14
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_effects.h`:12, `mogram_black_hole.h`:13
- `Telegram/SourceFiles/history/history_widget.cpp`: `mogram_effects.h`:10, `mogram_black_hole.h`:11
- `Telegram/SourceFiles/mainwindow.cpp`: `mogram_effects.h`:9
- `Telegram/SourceFiles/window/section_widget.cpp`: `mogram_effects.h`:9

## feed

- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_feed.h`:22

## forward

- `Telegram/SourceFiles/apiwrap.cpp`: `mogram_copy_forward.h`:9
- `Telegram/SourceFiles/boxes/share_box.cpp`: `mogram_copy_forward.h`:9
- `Telegram/SourceFiles/core/application.cpp`: `mogram_copy_forward.h`:27
- `Telegram/SourceFiles/data/data_peer.cpp`: `mogram_copy_forward.h`:9
- `Telegram/SourceFiles/history/history_item.cpp`: `mogram_copy_forward.h`:9

## ghost

- `Telegram/SourceFiles/api/api_send_progress.cpp`: `mogram_ghost.h`:17
- `Telegram/SourceFiles/api/api_updates.cpp`: `mogram_ghost.h`:11
- `Telegram/SourceFiles/apiwrap.cpp`: `mogram_ghost.h`:129
- `Telegram/SourceFiles/core/application.cpp`: `mogram_ghost.h`:30
- `Telegram/SourceFiles/data/data_histories.cpp`: `mogram_ghost.h`:40
- `Telegram/SourceFiles/data/data_replies_list.cpp`: `mogram_ghost.h`:27
- `Telegram/SourceFiles/data/data_stories.cpp`: `mogram_ghost.h`:31
- `Telegram/SourceFiles/history/history_item.cpp`: `mogram_ghost.h`:14
- `Telegram/SourceFiles/history/view/history_view_list_widget.cpp`: `mogram_ghost.h`:83
- `Telegram/SourceFiles/menu/menu_mark_as_read.cpp`: `mogram_ghost.h`:9
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_ghost.h`:10

## history

- `Telegram/SourceFiles/apiwrap.cpp`: `mogram_history.h`:130
- `Telegram/SourceFiles/core/application.cpp`: `mogram_history.h`:25
- `Telegram/SourceFiles/data/data_media_types.cpp`: `mogram_history.h`:10
- `Telegram/SourceFiles/data/data_session.cpp`: `mogram_history.h`:10
- `Telegram/SourceFiles/dialogs/dialogs_inner_widget.cpp`: `mogram_history.h`:12
- `Telegram/SourceFiles/history/history.cpp`: `mogram_history.h`:12
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_history.h`:16
- `Telegram/SourceFiles/history/history_item.cpp`: `mogram_history.h`:13, `mogram_history_filters.h`:16
- `Telegram/SourceFiles/history/history_widget.cpp`: `mogram_history.h`:101
- `Telegram/SourceFiles/history/view/history_view_bottom_info.cpp`: `mogram_history.h`:10
- `Telegram/SourceFiles/history/view/history_view_context_menu.cpp`: `mogram_history.h`:10
- `Telegram/SourceFiles/history/view/history_view_element.cpp`: `mogram_history_filters.h`:10
- `Telegram/SourceFiles/history/view/history_view_message.cpp`: `mogram_history.h`:59
- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_history.h`:20
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_history.h`:17

## inline

- `Telegram/SourceFiles/history/history_widget.cpp`: `mogram_inline_ui.h`:9
- `Telegram/SourceFiles/history/view/controls/history_view_compose_controls.cpp`: `mogram_inline_ui.h`:9

## lang

- `Telegram/SourceFiles/boxes/filters/edit_filter_box.cpp`: `mogram_lang.h`:11
- `Telegram/SourceFiles/boxes/sticker_set_box.cpp`: `mogram_lang.h`:8
- `Telegram/SourceFiles/dialogs/dialogs_inner_widget.cpp`: `mogram_lang.h`:11
- `Telegram/SourceFiles/dialogs/dialogs_widget.cpp`: `mogram_lang.h`:8
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_lang.h`:9
- `Telegram/SourceFiles/history/view/history_view_context_menu.cpp`: `mogram_lang.h`:8
- `Telegram/SourceFiles/history/view/reactions/history_view_reactions_selector.cpp`: `mogram_lang.h`:49
- `Telegram/SourceFiles/info/profile/info_profile_actions.cpp`: `mogram_lang.h`:10
- `Telegram/SourceFiles/info/profile/info_profile_top_bar.cpp`: `mogram_lang.h`:79
- `Telegram/SourceFiles/lang/translate_external_provider.cpp`: `mogram_lang.h`:4
- `Telegram/SourceFiles/media/player/media_player_widget.cpp`: `mogram_lang.h`:12
- `Telegram/SourceFiles/media/view/media_view_pdf.cpp`: `mogram_lang.h`:5
- `Telegram/SourceFiles/settings/sections/settings_main.cpp`: `mogram_lang.h`:9
- `Telegram/SourceFiles/ui/boxes/peer_qr_box.cpp`: `mogram_lang.h`:33
- `Telegram/SourceFiles/wallet/wallet_content.cpp`: `mogram_lang.h`:56
- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_lang.h`:12
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_lang.h`:9

## misc

- `Telegram/SourceFiles/boxes/peers/edit_peer_color_box.cpp`: `mogram_misc.h`:51
- `Telegram/SourceFiles/boxes/sticker_set_box.cpp`: `mogram_misc.h`:10
- `Telegram/SourceFiles/core/application.cpp`: `mogram_misc.h`:31
- `Telegram/SourceFiles/data/components/sponsored_messages.cpp`: `mogram_misc.h`:26
- `Telegram/SourceFiles/data/data_peer.cpp`: `mogram_misc.h`:10
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_misc.h`:164
- `Telegram/SourceFiles/history/view/history_view_bottom_info.cpp`: `mogram_misc.h`:11
- `Telegram/SourceFiles/history/view/history_view_context_menu.cpp`: `mogram_misc.h`:20
- `Telegram/SourceFiles/info/profile/info_profile_actions.cpp`: `mogram_misc.h`:26, `mogram_datereg.h`:27
- `Telegram/SourceFiles/info/profile/info_profile_top_bar.cpp`: `mogram_misc.h`:80
- `Telegram/SourceFiles/lang/lang_instance.cpp`: `mogram_misc.h`:9
- `Telegram/SourceFiles/platform/win/tray_win.cpp`: `mogram_misc.h`:10
- `Telegram/SourceFiles/window/main_window.cpp`: `mogram_misc.h`:9
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_misc.h`:15

## msginfo

- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_message_info.h`:11

## music

- `Telegram/SourceFiles/api/api_updates.cpp`: `mogram_tyanka_hikka.h`:9
- `Telegram/SourceFiles/core/application.cpp`: `mogram_music_ui.h`:20, `mogram_tyanka_hikka.h`:21
- `Telegram/SourceFiles/dialogs/dialogs_inner_widget.h`: `mogram_music_presence.h`:21
- `Telegram/SourceFiles/history/history.cpp`: `mogram_tyanka_hikka.h`:9
- `Telegram/SourceFiles/history/history_inner_widget.h`: `mogram_music_presence.h`:27
- `Telegram/SourceFiles/history/history_widget.cpp`: `mogram_island.h`:12
- `Telegram/SourceFiles/history/view/history_view_list_widget.h`: `mogram_music_presence.h`:20
- `Telegram/SourceFiles/history/view/history_view_top_bar_widget.cpp`: `mogram_music_presence.h`:13
- `Telegram/SourceFiles/history/view/history_view_top_bar_widget.h`: `mogram_music_presence.h`:10
- `Telegram/SourceFiles/info/profile/info_profile_actions.cpp`: `mogram_music_presence.h`:29, `mogram_music_ui.h`:30, `mogram_soundcloud.h`:31
- `Telegram/SourceFiles/info/profile/info_profile_top_bar.h`: `mogram_music_presence.h`:15
- `Telegram/SourceFiles/mainwidget.cpp`: `mogram_music_ui.h`:10, `mogram_island.h`:74
- `Telegram/SourceFiles/media/player/media_player_instance.cpp`: `mogram_music_ui.h`:10
- `Telegram/SourceFiles/media/player/media_player_widget.cpp`: `mogram_soundcloud.h`:9, `mogram_music_ui.h`:10
- `Telegram/SourceFiles/ui/boxes/peer_qr_box.cpp`: `mogram_player_style.h`:34
- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_music_ui.h`:21

## notes

- `Telegram/SourceFiles/dialogs/ui/dialogs_layout.cpp`: `mogram_notes.h`:9
- `Telegram/SourceFiles/history/view/history_view_top_bar_widget.cpp`: `mogram_notes.h`:12
- `Telegram/SourceFiles/info/profile/info_profile_actions.cpp`: `mogram_notes.h`:28

## passcode

- `Telegram/SourceFiles/boxes/passcode_box.cpp`: `mogram_fake_passcode.h`:43
- `Telegram/SourceFiles/core/application.cpp`: `mogram_passcode_guard.h`:26, `mogram_fake_passcode.h`:29
- `Telegram/SourceFiles/window/window_lock_widgets.cpp`: `mogram_lock_screen.h`:33, `mogram_passcode_guard.h`:34, `mogram_fake_passcode.h`:35

## peek

- `Telegram/SourceFiles/api/api_updates.cpp`: `mogram_peek.h`:10
- `Telegram/SourceFiles/history/view/history_view_top_bar_widget.cpp`: `mogram_peek.h`:10
- `Telegram/SourceFiles/info/profile/info_profile_status_label.cpp`: `mogram_peek.h`:9
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_peek.h`:11

## perf

- `Telegram/SourceFiles/core/application.cpp`: `mogram_perf.h`:10

## pet

- `Telegram/SourceFiles/core/application.cpp`: `mogram_pet.h`:9
- `Telegram/SourceFiles/history/history_widget.cpp`: `mogram_pet.h`:13

## plugins

- `Telegram/SourceFiles/api/api_updates.cpp`: `mogram_plugin_api.h`:87
- `Telegram/SourceFiles/apiwrap.cpp`: `mogram_plugin_install.h`:125
- `Telegram/SourceFiles/boxes/peers/edit_peer_color_box.cpp`: `mogram_plugin_install.h`:52
- `Telegram/SourceFiles/core/application.cpp`: `mogram_plugin_api.h`:11, `mogram_plugins.h`:12
- `Telegram/SourceFiles/data/data_document_resolver.cpp`: `mogram_plugin_install.h`:8
- `Telegram/SourceFiles/data/data_file_click_handler.cpp`: `mogram_plugin_install.h`:9
- `Telegram/SourceFiles/data/data_send_action.cpp`: `mogram_plugin_api.h`:8
- `Telegram/SourceFiles/history/history_item.cpp`: `mogram_plugin_api.h`:12
- `Telegram/SourceFiles/history/history_widget.cpp`: `mogram_plugin_install.h`:104
- `Telegram/SourceFiles/history/view/history_view_bottom_info.cpp`: `mogram_plugin_api.h`:8
- `Telegram/SourceFiles/history/view/history_view_context_menu.cpp`: `mogram_plugin_install.h`:11
- `Telegram/SourceFiles/history/view/history_view_top_bar_widget.cpp`: `mogram_plugin_install.h`:14
- `Telegram/SourceFiles/inline_bots/bot_attach_web_view.cpp`: `mogram_plugin_install.h`:9
- `Telegram/SourceFiles/mtproto/mtp_instance.cpp`: `mogram_plugins.h`:18
- `Telegram/SourceFiles/settings/sections/settings_information.cpp`: `mogram_plugin_install.h`:10
- `Telegram/SourceFiles/settings/sections/settings_main.cpp`: `mogram_plugin_install.h`:106
- `Telegram/SourceFiles/settings/settings_builder.cpp`: `mogram_plugin_install.h`:23
- `Telegram/SourceFiles/settings/settings_credits_graphics.cpp`: `mogram_plugin_install.h`:11
- `Telegram/SourceFiles/settings/settings_power_saving.cpp`: `mogram_plugin_install.h`:10
- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_plugin_install.h`:18
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_plugin_install.h`:14
- `Telegram/SourceFiles/window/window_session_controller.cpp`: `mogram_plugin_api.h`:8, `mogram_plugin_install.h`:9

## quote

- `Telegram/SourceFiles/core/application.cpp`: `mogram_quote.h`:15
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_quote.h`:14

## saveinator

- `Telegram/SourceFiles/core/application.cpp`: `mogram_saveinator.h`:32
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_saveinator.h`:165
- `Telegram/SourceFiles/history/history_widget.cpp`: `mogram_saveinator.h`:102
- `Telegram/SourceFiles/history/view/history_view_chat_section.cpp`: `mogram_saveinator.h`:9
- `Telegram/SourceFiles/history/view/history_view_context_menu.cpp`: `mogram_saveinator.h`:21

## scam

- `Telegram/SourceFiles/core/application.cpp`: `mogram_scam.h`:16
- `Telegram/SourceFiles/core/click_handler_types.cpp`: `mogram_scam.h`:10
- `Telegram/SourceFiles/history/history_item.cpp`: `mogram_scam.h`:11
- `Telegram/SourceFiles/history/history_item_components.cpp`: `mogram_scam.h`:11
- `Telegram/SourceFiles/history/view/history_view_message.cpp`: `mogram_scam.h`:10

## settings

- `Telegram/SourceFiles/core/application.cpp`: `mogram_settings.h`:19, `mogram_settings_box.h`:22, `mogram_network_settings.h`:23
- `Telegram/SourceFiles/data/data_chat_filters.cpp`: `mogram_settings.h`:10
- `Telegram/SourceFiles/data/data_peer_values.cpp`: `mogram_settings.h`:9, `mogram_settings.h`:10
- `Telegram/SourceFiles/data/data_user.cpp`: `mogram_settings.h`:9
- `Telegram/SourceFiles/dialogs/dialogs_widget.cpp`: `mogram_settings.h`:11
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_settings.h`:15
- `Telegram/SourceFiles/history/view/history_view_bottom_info.cpp`: `mogram_settings.h`:12
- `Telegram/SourceFiles/history/view/history_view_list_widget.cpp`: `mogram_settings.h`:84
- `Telegram/SourceFiles/history/view/media/history_view_gif.cpp`: `mogram_settings.h`:68
- `Telegram/SourceFiles/history/view/media/history_view_sticker.cpp`: `mogram_settings.h`:39
- `Telegram/SourceFiles/info/info_wrap_widget.cpp`: `mogram_settings_box.h`:10
- `Telegram/SourceFiles/info/profile/info_profile_actions.cpp`: `mogram_settings.h`:32
- `Telegram/SourceFiles/lang/lang_tag.cpp`: `mogram_settings.h`:12
- `Telegram/SourceFiles/lang/translate_external_provider.cpp`: `mogram_settings.h`:3
- `Telegram/SourceFiles/lang/translate_provider.cpp`: `mogram_settings.h`:11
- `Telegram/SourceFiles/main/main_domain.cpp`: `mogram_settings.h`:20
- `Telegram/SourceFiles/mainwidget.cpp`: `mogram_settings.h`:75
- `Telegram/SourceFiles/mainwindow.cpp`: `mogram_settings.h`:55
- `Telegram/SourceFiles/media/player/media_player_instance.cpp`: `mogram_settings.h`:9
- `Telegram/SourceFiles/media/player/media_player_widget.cpp`: `mogram_settings.h`:11
- `Telegram/SourceFiles/media/view/media_view_pdf.cpp`: `mogram_settings.h`:6
- `Telegram/SourceFiles/media/view/media_view_playback_controls.cpp`: `mogram_settings.h`:23
- `Telegram/SourceFiles/settings/sections/settings_main.cpp`: `mogram_settings_box.h`:107
- `Telegram/SourceFiles/settings/settings_common.cpp`: `mogram_settings_box.h`:34
- `Telegram/SourceFiles/storage/download_manager_mtproto.cpp`: `mogram_settings.h`:9
- `Telegram/SourceFiles/ui/boxes/peer_qr_box.cpp`: `mogram_settings.h`:35
- `Telegram/SourceFiles/ui/chat/attach/attach_bot_webview.cpp`: `mogram_settings.h`:42
- `Telegram/SourceFiles/window/main_window.cpp`: `mogram_settings.h`:11
- `Telegram/SourceFiles/window/window_filters_menu.cpp`: `mogram_settings.h`:58
- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_settings.h`:13

## snippets

- `Telegram/SourceFiles/apiwrap.cpp`: `mogram_snippets.h`:10

## stash

- `Telegram/SourceFiles/history/history.cpp`: `mogram_compose_stash.h`:11
- `Telegram/SourceFiles/history/view/controls/history_view_compose_stash.cpp`: `mogram_compose_stash.h`:9

## stories

- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_story_post.h`:11
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_story_post.h`:13

## streamer

- `Telegram/SourceFiles/boxes/edit_privacy_box.cpp`: `mogram_streamer.h`:50
- `Telegram/SourceFiles/boxes/peers/edit_peer_invite_link.cpp`: `mogram_streamer.h`:66
- `Telegram/SourceFiles/boxes/peers/edit_peer_usernames_list.cpp`: `mogram_streamer.h`:36
- `Telegram/SourceFiles/boxes/peers/peer_short_info_box.cpp`: `mogram_streamer.h`:14
- `Telegram/SourceFiles/core/application.cpp`: `mogram_streamer.h`:24
- `Telegram/SourceFiles/core/local_url_handlers.cpp`: `mogram_streamer.h`:83
- `Telegram/SourceFiles/dialogs/dialogs_inner_widget.cpp`: `mogram_streamer.h`:116
- `Telegram/SourceFiles/history/history_inner_widget.cpp`: `mogram_streamer.h`:211
- `Telegram/SourceFiles/info/profile/info_profile_actions.cpp`: `mogram_streamer.h`:36
- `Telegram/SourceFiles/info/profile/info_profile_values.cpp`: `mogram_streamer.h`:42
- `Telegram/SourceFiles/settings/sections/settings_information.cpp`: `mogram_streamer.h`:132
- `Telegram/SourceFiles/settings/sections/settings_main.cpp`: `mogram_streamer.h`:12
- `Telegram/SourceFiles/window/notifications_manager.cpp`: `mogram_streamer.h`:48
- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_streamer.h`:109

## tiktok

- `Telegram/SourceFiles/history/view/history_view_top_bar_widget.cpp`: `mogram_tiktok.h`:11
- `Telegram/SourceFiles/mainwidget.cpp`: `mogram_tiktok.h`:9
- `Telegram/SourceFiles/window/window_session_controller.cpp`: `mogram_tiktok.h`:11

## tweaks

- `Telegram/SourceFiles/core/application.cpp`: `mogram_tweaks.h`:28
- `Telegram/SourceFiles/data/data_media_types.cpp`: `mogram_tweaks.h`:9
- `Telegram/SourceFiles/dialogs/dialogs_widget.cpp`: `mogram_tweaks.h`:10
- `Telegram/SourceFiles/history/history.cpp`: `mogram_tweaks.h`:10
- `Telegram/SourceFiles/history/view/history_view_text_helper.cpp`: `mogram_tweaks.h`:9
- `Telegram/SourceFiles/storage/localimageloader.cpp`: `mogram_tweaks.h`:9
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_tweaks.h`:12

## ui

- `Telegram/SourceFiles/boxes/delete_messages_box.cpp`: `mogram_box_parts.h`:26
- `Telegram/SourceFiles/boxes/peers/edit_peer_color_box.cpp`: `mogram_box_parts.h`:53
- `Telegram/SourceFiles/boxes/report_messages_box.cpp`: `mogram_report_box.h`:20
- `Telegram/SourceFiles/boxes/send_files_box.cpp`: `mogram_box_parts.h`:80
- `Telegram/SourceFiles/info/profile/info_profile_actions.cpp`: `mogram_box_parts.h`:33
- `Telegram/SourceFiles/info/profile/info_profile_top_bar.cpp`: `mogram_box_parts.h`:83
- `Telegram/SourceFiles/settings/sections/settings_information.cpp`: `mogram_box_parts.h`:11
- `Telegram/SourceFiles/settings/sections/settings_main.cpp`: `mogram_box_parts.h`:13
- `Telegram/SourceFiles/settings/settings_builder.cpp`: `mogram_box_parts.h`:24
- `Telegram/SourceFiles/settings/settings_power_saving.cpp`: `mogram_box_parts.h`:11
- `Telegram/SourceFiles/ui/boxes/peer_qr_box.cpp`: `mogram_box_parts.h`:36, `mogram_profile_gif.h`:37
- `Telegram/SourceFiles/wallet/wallet_content.cpp`: `mogram_box_parts.h`:57
- `Telegram/SourceFiles/window/window_main_menu.cpp`: `mogram_box_parts.h`:19
- `Telegram/SourceFiles/window/window_peer_menu.cpp`: `mogram_box_parts.h`:55

## update

- `Telegram/SourceFiles/core/application.cpp`: `mogram_update.h`:33
