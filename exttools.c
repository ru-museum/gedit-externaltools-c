#include <sys/stat.h>
#include <unistd.h>
#include <tepl/tepl.h>
#include <gedit/gedit-app.h>
#include <gedit/gedit-app-activatable.h>
#include <gedit/gedit-window.h>
#include <gedit/gedit-window-activatable.h>
#include <gedit/gedit-menu-extension.h>
#include <gedit/gedit-document.h>
#include <gedit/gedit-commands.h>
#include <libpeas/peas.h>
#include <libpeas-gtk/peas-gtk.h>

/* =========================================================================
 * 共通ユーティリティ・ツール設定管理 (.tools.ini)
 * ========================================================================= */
static GList *active_app_plugins = NULL;

typedef struct {
    gchar *shortcut;
    gchar *save_mode;     /* nothing, current, all */
    gchar *input_mode;    /* nothing, document, selection, line, word */
    gchar *output_mode;   /* output-panel, replace-document, replace-selection, insert, new-document */
    gchar *applicability; /* all, not-untitled, local, remote */
    gchar *languages;     /* comma-separated language ids, empty = all */
} ToolConfig;

static void
tool_config_free (ToolConfig *cfg)
{
    if (!cfg) return;
    g_free (cfg->shortcut);
    g_free (cfg->save_mode);
    g_free (cfg->input_mode);
    g_free (cfg->output_mode);
    g_free (cfg->applicability);
    g_free (cfg->languages);
    g_free (cfg);
}

static gchar *
get_tools_dir (void)
{
    gchar *dir = g_build_filename (g_get_user_config_dir (), "gedit", "tools", NULL);
    g_mkdir_with_parents (dir, 0755);
    return dir;
}

static gchar *
get_config_file (void)
{
    g_autofree gchar *dir = get_tools_dir ();
    return g_build_filename (dir, ".tools.ini", NULL);
}

static ToolConfig *
load_tool_config (const gchar *script_name)
{
    ToolConfig *cfg = g_new0 (ToolConfig, 1);
    g_autofree gchar *ini_path = get_config_file ();
    g_autoptr (GKeyFile) kf = g_key_file_new ();

    if (g_key_file_load_from_file (kf, ini_path, G_KEY_FILE_NONE, NULL)) {
        cfg->shortcut      = g_key_file_get_string (kf, script_name, "Shortcut", NULL);
        cfg->save_mode     = g_key_file_get_string (kf, script_name, "Save", NULL);
        cfg->input_mode    = g_key_file_get_string (kf, script_name, "Input", NULL);
        cfg->output_mode   = g_key_file_get_string (kf, script_name, "Output", NULL);
        cfg->applicability = g_key_file_get_string (kf, script_name, "Applicability", NULL);
        cfg->languages     = g_key_file_get_string (kf, script_name, "Languages", NULL);
    }

    if (!cfg->save_mode)     cfg->save_mode     = g_strdup ("nothing");
    if (!cfg->input_mode)    cfg->input_mode    = g_strdup ("nothing");
    if (!cfg->output_mode)   cfg->output_mode   = g_strdup ("output-panel");
    if (!cfg->applicability) cfg->applicability = g_strdup ("all");
    if (!cfg->languages)     cfg->languages     = g_strdup ("");
    return cfg;
}

static void
save_tool_config (const gchar *script_name, ToolConfig *cfg)
{
    g_autofree gchar *ini_path = get_config_file ();
    g_autoptr (GKeyFile) kf = g_key_file_new ();
    g_key_file_load_from_file (kf, ini_path, G_KEY_FILE_NONE, NULL);

    if (cfg == NULL) {
        g_key_file_remove_group (kf, script_name, NULL);
    } else {
        if (cfg->shortcut && *cfg->shortcut)
            g_key_file_set_string (kf, script_name, "Shortcut", cfg->shortcut);
        else
            g_key_file_remove_key (kf, script_name, "Shortcut", NULL);

        g_key_file_set_string (kf, script_name, "Save",          cfg->save_mode);
        g_key_file_set_string (kf, script_name, "Input",         cfg->input_mode);
        g_key_file_set_string (kf, script_name, "Output",        cfg->output_mode);
        g_key_file_set_string (kf, script_name, "Applicability", cfg->applicability);
        g_key_file_set_string (kf, script_name, "Languages",     cfg->languages ? cfg->languages : "");
    }
    g_key_file_save_to_file (kf, ini_path, NULL);
}

/* =========================================================================
 * 1. AppActivatable（メニュー拡張とショートカット割り当て）
 * ========================================================================= */
#define EXT_TOOLS_TYPE_APP_PLUGIN (ext_tools_app_plugin_get_type ())
G_DECLARE_FINAL_TYPE (ExtToolsAppPlugin, ext_tools_app_plugin, EXT_TOOLS, APP_PLUGIN, GObject)

struct _ExtToolsAppPlugin {
    GObject parent_instance;
    GeditApp *app;
    GeditMenuExtension *menu_ext;
};

static void gedit_app_activatable_iface_init (GeditAppActivatableInterface *iface);

G_DEFINE_DYNAMIC_TYPE_EXTENDED (ExtToolsAppPlugin, ext_tools_app_plugin, G_TYPE_OBJECT, 0,
    G_IMPLEMENT_INTERFACE_DYNAMIC (GEDIT_TYPE_APP_ACTIVATABLE, gedit_app_activatable_iface_init))

enum { PROP_APP_0, PROP_APP };

static void
build_tools_menu (ExtToolsAppPlugin *plugin)
{
    if (plugin->menu_ext == NULL) return;
    gedit_menu_extension_remove_items (plugin->menu_ext);

    GMenu *submenu = g_menu_new ();
    GMenu *tools_section = g_menu_new ();

    g_autofree gchar *tools_dir = get_tools_dir ();
    GDir *dir = g_dir_open (tools_dir, 0, NULL);

    if (dir != NULL) {
        const gchar *name;
        while ((name = g_dir_read_name (dir)) != NULL) {
            if (name[0] == '.') continue;

            g_autofree gchar *detailed_action = g_strdup_printf ("win.run-ext-tool::%s", name);
            GMenuItem *item = g_menu_item_new (name, detailed_action);
            g_menu_append_item (tools_section, item);
            g_object_unref (item);

            ToolConfig *cfg = load_tool_config (name);
            if (cfg->shortcut != NULL && *cfg->shortcut != '\0') {
                const gchar *accels[] = { cfg->shortcut, NULL };
                gtk_application_set_accels_for_action (GTK_APPLICATION (plugin->app), detailed_action, accels);
            } else {
                const gchar *empty_accels[] = { NULL };
                gtk_application_set_accels_for_action (GTK_APPLICATION (plugin->app), detailed_action, empty_accels);
            }
            tool_config_free (cfg);
        }
        g_dir_close (dir);
    }

    g_menu_append_section (submenu, NULL, G_MENU_MODEL (tools_section));
    g_object_unref (tools_section);

    GMenu *manage_section = g_menu_new ();
    GMenuItem *manage_item = g_menu_item_new ("Manage External Tools...", "win.manage-ext-tools");
    g_menu_append_item (manage_section, manage_item);
    g_object_unref (manage_item);

    g_menu_append_section (submenu, NULL, G_MENU_MODEL (manage_section));
    g_object_unref (manage_section);

    GMenuItem *root_item = g_menu_item_new_submenu ("External Tools", G_MENU_MODEL (submenu));
    gedit_menu_extension_append_menu_item (plugin->menu_ext, root_item);
    g_object_unref (root_item);
    g_object_unref (submenu);
}

static void
reload_all_menus (void)
{
    for (GList *l = active_app_plugins; l != NULL; l = l->next) {
        build_tools_menu (EXT_TOOLS_APP_PLUGIN (l->data));
    }
}

static void
ext_tools_app_plugin_activate (GeditAppActivatable *activatable)
{
    ExtToolsAppPlugin *plugin = EXT_TOOLS_APP_PLUGIN (activatable);
    active_app_plugins = g_list_append (active_app_plugins, plugin);
    plugin->menu_ext = gedit_app_activatable_extend_menu (activatable, "tools-section");
    build_tools_menu (plugin);
}

static void
ext_tools_app_plugin_deactivate (GeditAppActivatable *activatable)
{
    ExtToolsAppPlugin *plugin = EXT_TOOLS_APP_PLUGIN (activatable);
    active_app_plugins = g_list_remove (active_app_plugins, plugin);
    g_clear_object (&plugin->menu_ext);
}

static void
ext_tools_app_plugin_set_property (GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
    ExtToolsAppPlugin *plugin = EXT_TOOLS_APP_PLUGIN (object);
    if (prop_id == PROP_APP) plugin->app = GEDIT_APP (g_value_dup_object (value));
}

static void
ext_tools_app_plugin_get_property (GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
    ExtToolsAppPlugin *plugin = EXT_TOOLS_APP_PLUGIN (object);
    if (prop_id == PROP_APP) g_value_set_object (value, plugin->app);
}

static void
ext_tools_app_plugin_dispose (GObject *object)
{
    ExtToolsAppPlugin *plugin = EXT_TOOLS_APP_PLUGIN (object);
    g_clear_object (&plugin->menu_ext);
    g_clear_object (&plugin->app);
    G_OBJECT_CLASS (ext_tools_app_plugin_parent_class)->dispose (object);
}

static void
ext_tools_app_plugin_class_init (ExtToolsAppPluginClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS (klass);
    object_class->dispose = ext_tools_app_plugin_dispose;
    object_class->set_property = ext_tools_app_plugin_set_property;
    object_class->get_property = ext_tools_app_plugin_get_property;
    g_object_class_override_property (object_class, PROP_APP, "app");
}

static void ext_tools_app_plugin_class_finalize (ExtToolsAppPluginClass *klass) {}
static void ext_tools_app_plugin_init (ExtToolsAppPlugin *plugin) {}

static void
gedit_app_activatable_iface_init (GeditAppActivatableInterface *iface)
{
    iface->activate = ext_tools_app_plugin_activate;
    iface->deactivate = ext_tools_app_plugin_deactivate;
}

/* =========================================================================
 * 2. 管理画面UI（Save / Input / Output / Applicability / Languages 対応）
 * ========================================================================= */
typedef struct {
    GtkListBox *list_box;
		GtkSourceBuffer *buffer;				 /* シンタックスハイライト: GtkTextBuffer * から変更 */
    GtkEntry *name_entry;
    GtkEntry *shortcut_entry;
    GtkComboBoxText *save_combo;
    GtkComboBoxText *input_combo;
    GtkComboBoxText *output_combo;
    GtkComboBoxText *app_combo;
    GtkEntry *lang_entry;
    GtkListBox *lang_list_box;     	 /* 言語選択リスト */
    GtkToggleButton *all_langs_chk;  /* All languages チェック */
    gboolean updating_langs;         /* 再帰更新防止フラグ */
		gchar *current_name;             /* 選択中の元のツール名 */
} ManagerWidgets;


/* チェックボックスの状態から lang_entry の文字列（"c, cpp" 等）を更新 */
static void
sync_entry_from_lang_checks (ManagerWidgets *mw)
{
    if (mw->updating_langs) return;
    mw->updating_langs = TRUE;

    if (gtk_toggle_button_get_active (mw->all_langs_chk)) {
        gtk_entry_set_text (mw->lang_entry, "");
        mw->updating_langs = FALSE;
        return;
    }

    GString *str = g_string_new ("");
    GList *rows = gtk_container_get_children (GTK_CONTAINER (mw->lang_list_box));
    for (GList *l = rows; l != NULL; l = l->next) {
        GtkWidget *chk = gtk_bin_get_child (GTK_BIN (l->data));
        if (GTK_IS_TOGGLE_BUTTON (chk) && gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (chk))) {
            const gchar *lang_id = (const gchar *)g_object_get_data (G_OBJECT (chk), "lang-id");
            if (lang_id) {
                if (str->len > 0) g_string_append (str, ", ");
                g_string_append (str, lang_id);
            }
        }
    }
    g_list_free (rows);

    gtk_entry_set_text (mw->lang_entry, str->str);
    g_string_free (str, TRUE);
    mw->updating_langs = FALSE;
}

/* lang_entry の文字列からチェックボックスの状態を復元 */
static void
sync_lang_checks_from_entry (ManagerWidgets *mw)
{
    if (mw->updating_langs) return;
    mw->updating_langs = TRUE;

    const gchar *text = gtk_entry_get_text (mw->lang_entry);
    gboolean is_all = (text == NULL || *text == '\0');
    gtk_toggle_button_set_active (mw->all_langs_chk, is_all);

    g_auto (GStrv) selected = is_all ? NULL : g_strsplit (text, ",", -1);
    if (selected) {
        for (gint i = 0; selected[i] != NULL; i++) g_strstrip (selected[i]);
    }

    GList *rows = gtk_container_get_children (GTK_CONTAINER (mw->lang_list_box));
    for (GList *l = rows; l != NULL; l = l->next) {
        GtkWidget *chk = gtk_bin_get_child (GTK_BIN (l->data));
        if (GTK_IS_TOGGLE_BUTTON (chk)) {
            const gchar *lang_id = (const gchar *)g_object_get_data (G_OBJECT (chk), "lang-id");
            gboolean active = FALSE;
            if (!is_all && selected && lang_id) {
                for (gint i = 0; selected[i] != NULL; i++) {
                    if (g_ascii_strcasecmp (selected[i], lang_id) == 0) {
                        active = TRUE;
                        break;
                    }
                }
            }
            gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (chk), active);
        }
    }
    g_list_free (rows);
    mw->updating_langs = FALSE;
}

static void
on_all_langs_toggled (GtkToggleButton *btn, gpointer user_data)
{
    ManagerWidgets *mw = (ManagerWidgets *)user_data;
    if (mw->updating_langs) return;

    if (gtk_toggle_button_get_active (btn)) {
        mw->updating_langs = TRUE;
        GList *rows = gtk_container_get_children (GTK_CONTAINER (mw->lang_list_box));
        for (GList *l = rows; l != NULL; l = l->next) {
            GtkWidget *chk = gtk_bin_get_child (GTK_BIN (l->data));
            if (GTK_IS_TOGGLE_BUTTON (chk)) {
                gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (chk), FALSE);
            }
        }
        g_list_free (rows);
        gtk_entry_set_text (mw->lang_entry, "");
        mw->updating_langs = FALSE;
    }
}

static void
on_lang_item_toggled (GtkToggleButton *btn, gpointer user_data)
{
    ManagerWidgets *mw = (ManagerWidgets *)user_data;
    if (mw->updating_langs) return;

    if (gtk_toggle_button_get_active (btn)) {
        mw->updating_langs = TRUE;
        gtk_toggle_button_set_active (mw->all_langs_chk, FALSE);
        mw->updating_langs = FALSE;
    }
    sync_entry_from_lang_checks (mw);
}

static void
manager_widgets_free (gpointer data)
{
    ManagerWidgets *mw = (ManagerWidgets *)data;
    if (!mw) return;
    g_free (mw->current_name);
    g_free (mw);
}

static void
reload_list (ManagerWidgets *mw)
{
    GList *children = gtk_container_get_children (GTK_CONTAINER (mw->list_box));
    for (GList *iter = children; iter != NULL; iter = g_list_next (iter)) {
        gtk_widget_destroy (GTK_WIDGET (iter->data));
    }
    g_list_free (children);

    g_autofree gchar *dir_path = get_tools_dir ();
    GDir *dir = g_dir_open (dir_path, 0, NULL);
    if (dir != NULL) {
        const gchar *name;

		while ((name = g_dir_read_name (dir)) != NULL) {
		if (name[0] == '.') continue;
		GtkWidget *label = gtk_label_new (name);
		gtk_widget_set_halign (label, GTK_ALIGN_START);
		gtk_widget_set_margin_start (label, 6);
		gtk_widget_set_margin_top (label, 4);
		gtk_widget_set_margin_bottom (label, 4);
		gtk_list_box_insert (mw->list_box, label, -1);
		}
		g_dir_close (dir);
		}
		gtk_widget_show_all (GTK_WIDGET (mw->list_box));
}


static void
update_editor_highlight (ManagerWidgets *mw, const gchar *filename)
{
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds (GTK_TEXT_BUFFER (mw->buffer), &start, &end);
    g_autofree gchar *text = gtk_text_buffer_get_text (GTK_TEXT_BUFFER (mw->buffer), &start, &end, FALSE);

    /* 先頭行（シバン）を抽出 */
    g_autofree gchar *first_line = NULL;
    const gchar *nl = strchr (text, '\n');
    if (nl != NULL) {
        first_line = g_strndup (text, nl - text);
    } else {
        first_line = g_strdup (text);
    }

    GtkSourceLanguageManager *lm = gtk_source_language_manager_get_default ();
    GtkSourceLanguage *lang = NULL;

    /* シバン判定（python / perl / ruby / php / node 等） */
    if (g_str_has_prefix (first_line, "#!")) {
        if (strstr (first_line, "python"))      lang = gtk_source_language_manager_get_language (lm, "python3");
        else if (strstr (first_line, "perl"))   lang = gtk_source_language_manager_get_language (lm, "perl");
        else if (strstr (first_line, "ruby"))   lang = gtk_source_language_manager_get_language (lm, "ruby");
        else if (strstr (first_line, "node"))   lang = gtk_source_language_manager_get_language (lm, "js");
        else if (strstr (first_line, "php"))    lang = gtk_source_language_manager_get_language (lm, "php");
        else                                    lang = gtk_source_language_manager_get_language (lm, "sh");
    }

    /* シバンで決まらなければファイル名拡張子から推測 */
    if (lang == NULL && filename != NULL && *filename != '\0') {
        lang = gtk_source_language_manager_guess_language (lm, filename, NULL);
    }

    /* それでも不明ならデフォルトで sh (Bash) を適用 */
    if (lang == NULL) {
        lang = gtk_source_language_manager_get_language (lm, "sh");
    }

    gtk_source_buffer_set_language (mw->buffer, lang);
}


static void
on_row_selected (GtkListBox *box, GtkListBoxRow *row, gpointer user_data)
{
	ManagerWidgets *mw = (ManagerWidgets *)user_data;
	if (row == NULL) return;

	GtkWidget *label = gtk_bin_get_child (GTK_BIN (row));
	const gchar *filename = gtk_label_get_text (GTK_LABEL (label));

  g_free (mw->current_name);
  mw->current_name = g_strdup (filename); /* ← 追加 */

	gtk_entry_set_text (mw->name_entry, filename);
	sync_lang_checks_from_entry (mw);
	ToolConfig *cfg = load_tool_config (filename);
	gtk_entry_set_text (mw->shortcut_entry, cfg->shortcut ? cfg->shortcut : "");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->save_combo), cfg->save_mode);
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->input_combo), cfg->input_mode);
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->output_combo), cfg->output_mode);
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->app_combo), cfg->applicability);
	gtk_entry_set_text (mw->lang_entry, cfg->languages ? cfg->languages : "");
	tool_config_free (cfg);
	g_autofree gchar *dir = get_tools_dir ();
	g_autofree gchar *path = g_build_filename (dir, filename, NULL);
	g_autofree gchar *contents = NULL;
  if (g_file_get_contents (path, &contents, NULL, NULL)) {
      gtk_text_buffer_set_text (GTK_TEXT_BUFFER (mw->buffer), contents, -1);
      update_editor_highlight (mw, filename);
  }
}

static void
on_save_clicked (GtkButton *btn, gpointer user_data)
{
   ManagerWidgets *mw = (ManagerWidgets *)user_data;
    const gchar *filename = gtk_entry_get_text (mw->name_entry);
    if (filename == NULL || *filename == '\0') return;

    g_autofree gchar *dir = get_tools_dir ();

    /* 名前が変更された場合、古いファイルと設定を削除 */
    if (mw->current_name != NULL && g_strcmp0 (mw->current_name, filename) != 0) {
        g_autofree gchar *old_path = g_build_filename (dir, mw->current_name, NULL);
        unlink (old_path);
        save_tool_config (mw->current_name, NULL);
    }

    GtkTextIter start, end;
    gtk_text_buffer_get_bounds (GTK_TEXT_BUFFER (mw->buffer), &start, &end);
    g_autofree gchar *text = gtk_text_buffer_get_text (GTK_TEXT_BUFFER (mw->buffer), &start, &end, FALSE);

    g_autofree gchar *path = g_build_filename (dir, filename, NULL);
    g_file_set_contents (path, text, -1, NULL);
    chmod (path, 0755);

    ToolConfig cfg = {
        .shortcut      = (gchar *)gtk_entry_get_text (mw->shortcut_entry),
        .save_mode     = (gchar *)gtk_combo_box_get_active_id (GTK_COMBO_BOX (mw->save_combo)),
        .input_mode    = (gchar *)gtk_combo_box_get_active_id (GTK_COMBO_BOX (mw->input_combo)),
        .output_mode   = (gchar *)gtk_combo_box_get_active_id (GTK_COMBO_BOX (mw->output_combo)),
        .applicability = (gchar *)gtk_combo_box_get_active_id (GTK_COMBO_BOX (mw->app_combo)),
        .languages     = (gchar *)gtk_entry_get_text (mw->lang_entry),
    };
    save_tool_config (filename, &cfg);

    /* 現在の名前を更新 */
    g_free (mw->current_name);
    mw->current_name = g_strdup (filename);
		update_editor_highlight (mw, filename);
    reload_list (mw);
    reload_all_menus ();
}


static void
on_delete_clicked (GtkButton *btn, gpointer user_data)
{
	ManagerWidgets *mw = (ManagerWidgets *)user_data;
	const gchar *filename = gtk_entry_get_text (mw->name_entry);
	if (filename == NULL || *filename == '\0') return;
	g_autofree gchar *dir = get_tools_dir ();
	g_autofree gchar *path = g_build_filename (dir, filename, NULL);
	unlink (path);
	save_tool_config (filename, NULL);
	gtk_entry_set_text (mw->name_entry, "");
	gtk_entry_set_text (mw->shortcut_entry, "");
	gtk_entry_set_text (mw->lang_entry, "");
	sync_lang_checks_from_entry (mw);
	gtk_text_buffer_set_text (GTK_TEXT_BUFFER (mw->buffer), "", -1);
	reload_list (mw);
	reload_all_menus ();
	g_clear_pointer (&mw->current_name, g_free);
}

static void
on_new_clicked (GtkButton *btn, gpointer user_data)
{
	ManagerWidgets *mw = (ManagerWidgets *)user_data;
	g_clear_pointer (&mw->current_name, g_free);
	gtk_entry_set_text (mw->name_entry, "compile_c.sh");
	gtk_entry_set_text (mw->shortcut_entry, "<Control>F5");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->save_combo), "current");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->input_combo), "nothing");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->output_combo), "output-panel");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->app_combo), "local");
	gtk_entry_set_text (mw->lang_entry, "c, cpp");
	sync_lang_checks_from_entry (mw);
	gtk_text_buffer_set_text (GTK_TEXT_BUFFER (mw->buffer),
	"#!/bin/bash\ngcc -Wall \"$GEDIT_CURRENT_DOCUMENT_NAME\" -o \"${GEDIT_CURRENT_DOCUMENT_NAME%.*}\" && \"./${GEDIT_CURRENT_DOCUMENT_NAME%.*}\"\n", -1);
	update_editor_highlight (mw, "compile_c.sh");
}


static gboolean
on_shortcut_key_press (GtkWidget *widget, GdkEventKey *event, gpointer user_data)
{
    /* 修飾キー単体（ShiftやCtrlだけ押した瞬間）は無視 */
    if (event->is_modifier) {
        return TRUE;
    }

    /* Tabキーは通常のフォーカス移動に譲る */
    if (event->keyval == GDK_KEY_Tab || event->keyval == GDK_KEY_ISO_Left_Tab) {
        return FALSE;
    }

    GdkModifierType state = event->state & gtk_accelerator_get_default_mod_mask ();

    /* 修飾キーなしの BackSpace / Delete でショートカットをクリア */
    if (state == 0 && (event->keyval == GDK_KEY_BackSpace || event->keyval == GDK_KEY_Delete)) {
        gtk_entry_set_text (GTK_ENTRY (widget), "");
        return TRUE;
    }

    /* 有効なアクセラレータキーであれば "<Primary>F5" 形式に変換してセット */
    if (gtk_accelerator_valid (event->keyval, state)) {
        g_autofree gchar *accel = gtk_accelerator_name (event->keyval, state);
        gtk_entry_set_text (GTK_ENTRY (widget), accel);
    }

    /* 通常の文字入力イベントを止める */
    return TRUE;
}

static void
on_shortcut_clear_clicked (GtkButton *btn, gpointer user_data)
{
    ManagerWidgets *mw = (ManagerWidgets *)user_data;
    gtk_entry_set_text (mw->shortcut_entry, "");
}


static GtkWidget *
create_manager_widget (void)
{
	ManagerWidgets *mw = g_new0 (ManagerWidgets, 1);
	GtkWidget *hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_set_size_request (hbox, 760, 520);
	g_object_set (hbox, "margin", 10, NULL);

	/* 左ペイン：ツールリストと追加・削除ボタン */
	GtkWidget *left_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *scroll_list = gtk_scrolled_window_new (NULL, NULL);
	gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scroll_list), GTK_SHADOW_IN);
	gtk_widget_set_size_request (scroll_list, 190, -1);
	mw->list_box = GTK_LIST_BOX (gtk_list_box_new ());
	gtk_container_add (GTK_CONTAINER (scroll_list), GTK_WIDGET (mw->list_box));
	GtkWidget *btn_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
	GtkWidget *new_btn = gtk_button_new_with_label ("+ New");
	GtkWidget *del_btn = gtk_button_new_with_label ("- Delete");
	gtk_box_pack_start (GTK_BOX (btn_hbox), new_btn, TRUE, TRUE, 0);
	gtk_box_pack_start (GTK_BOX (btn_hbox), del_btn, TRUE, TRUE, 0);
	gtk_box_pack_start (GTK_BOX (left_vbox), scroll_list, TRUE, TRUE, 0);
	gtk_box_pack_start (GTK_BOX (left_vbox), btn_hbox, FALSE, FALSE, 0);

	/* 右ペイン：名前・ショートカット・エディタ・各種オプション */
	GtkWidget *right_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *top_grid = gtk_grid_new ();

	gtk_grid_set_column_spacing (GTK_GRID (top_grid), 8);
	gtk_grid_set_row_spacing (GTK_GRID (top_grid), 4);

	mw->name_entry = GTK_ENTRY (gtk_entry_new ());
	gtk_entry_set_placeholder_text (mw->name_entry, "script_name.sh");
	gtk_widget_set_hexpand (GTK_WIDGET (mw->name_entry), TRUE);

  /* Shortcut 入力UI（クリックしてキー入力 + Clearボタン） */
  GtkWidget *sc_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_widget_set_hexpand (sc_hbox, TRUE);

  mw->shortcut_entry = GTK_ENTRY (gtk_entry_new ());
  gtk_entry_set_placeholder_text (mw->shortcut_entry, "Click here and press shortcut keys...");
  gtk_editable_set_editable (GTK_EDITABLE (mw->shortcut_entry), FALSE);
  g_signal_connect (mw->shortcut_entry, "key-press-event", G_CALLBACK (on_shortcut_key_press), mw);

  GtkWidget *sc_clear_btn = gtk_button_new_with_label ("Clear");
  g_signal_connect (sc_clear_btn, "clicked", G_CALLBACK (on_shortcut_clear_clicked), mw);

  gtk_box_pack_start (GTK_BOX (sc_hbox), GTK_WIDGET (mw->shortcut_entry), TRUE, TRUE, 0);
  gtk_box_pack_start (GTK_BOX (sc_hbox), sc_clear_btn, FALSE, FALSE, 0);

  gtk_grid_attach (GTK_GRID (top_grid), gtk_label_new ("Tool Name:"), 0, 0, 1, 1);
  gtk_grid_attach (GTK_GRID (top_grid), GTK_WIDGET (mw->name_entry), 1, 0, 1, 1);
  gtk_grid_attach (GTK_GRID (top_grid), gtk_label_new ("Shortcut:"),  0, 1, 1, 1);
  gtk_grid_attach (GTK_GRID (top_grid), sc_hbox,                      1, 1, 1, 1);

	/* LABEL: Edit*/
	GtkWidget *edit_label = gtk_label_new ("Edit:");
  gtk_widget_set_halign (edit_label, GTK_ALIGN_START);

  GtkWidget *scroll_text = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scroll_text), GTK_SHADOW_IN);

  GtkWidget *source_view = gtk_source_view_new ();
  gtk_text_view_set_monospace (GTK_TEXT_VIEW (source_view), TRUE);
  gtk_source_view_set_show_line_numbers (GTK_SOURCE_VIEW (source_view), TRUE);
  gtk_source_view_set_auto_indent (GTK_SOURCE_VIEW (source_view), TRUE);
  gtk_source_view_set_tab_width (GTK_SOURCE_VIEW (source_view), 4);

  /* 行番号ガターの色と背景色を明確にするカスタムCSS */
  g_autoptr (GtkCssProvider) css_provider = gtk_css_provider_new ();
  const gchar *css_data =
      "textview border.left {"
      "background-color: #94a3b8;" /* 行番号欄の背景色（淡いブルーグレー） */
      "}";
  gtk_css_provider_load_from_data (css_provider, css_data, -1, NULL);
  gtk_style_context_add_provider (
      gtk_widget_get_style_context (source_view),
      GTK_STYLE_PROVIDER (css_provider),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

  mw->buffer = GTK_SOURCE_BUFFER (gtk_text_view_get_buffer (GTK_TEXT_VIEW (source_view)));
  gtk_source_buffer_set_highlight_syntax (mw->buffer, TRUE);

  /**
   * 安全にカラースキームを適用（ダークテーマ時は oblivion、通常時は tango / classic） 
   * 組み込みの scheme
   *   tango:    組み込まれていないので使用不適
   *   kate:     白背景で行番号が濃いグレー
   *   oblivion: 黒背景で行番号が明るいグレー 
   *   cobalt:   ダーク系でくっきり 
   */
  GtkSourceStyleSchemeManager *sm = gtk_source_style_scheme_manager_get_default ();
  GtkSourceStyleScheme *scheme = gtk_source_style_scheme_manager_get_scheme (sm, "oblivion");
  if (scheme == NULL) {
      scheme = gtk_source_style_scheme_manager_get_scheme (sm, "classic");
  }
  if (scheme != NULL) {
      gtk_source_buffer_set_style_scheme (mw->buffer, scheme);
  }
  gtk_container_add (GTK_CONTAINER (scroll_text), source_view);

	/* 下部オプション設定グリッド (Save / Input / Output / Applicability / Languages) */
	GtkWidget *opt_grid = gtk_grid_new ();
	gtk_grid_set_column_spacing (GTK_GRID (opt_grid), 8);
	gtk_grid_set_row_spacing (GTK_GRID (opt_grid), 4);
	mw->save_combo = GTK_COMBO_BOX_TEXT (gtk_combo_box_text_new ());
	gtk_combo_box_text_append (mw->save_combo, "nothing", "Nothing");
	gtk_combo_box_text_append (mw->save_combo, "current", "Current document");
	gtk_combo_box_text_append (mw->save_combo, "all",     "All documents");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->save_combo), "nothing");
	gtk_widget_set_hexpand (GTK_WIDGET (mw->save_combo), TRUE);
	mw->input_combo = GTK_COMBO_BOX_TEXT (gtk_combo_box_text_new ());
	gtk_combo_box_text_append (mw->input_combo, "nothing",   "Nothing");
	gtk_combo_box_text_append (mw->input_combo, "document",  "Current document");
	gtk_combo_box_text_append (mw->input_combo, "selection", "Current selection");
	gtk_combo_box_text_append (mw->input_combo, "line",      "Current line");
	gtk_combo_box_text_append (mw->input_combo, "word",      "Current word");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->input_combo), "nothing");
	gtk_widget_set_hexpand (GTK_WIDGET (mw->input_combo), TRUE);
	mw->output_combo = GTK_COMBO_BOX_TEXT (gtk_combo_box_text_new ());
	gtk_combo_box_text_append (mw->output_combo, "output-panel",      "Display in bottom pane");
	gtk_combo_box_text_append (mw->output_combo, "replace-document",  "Replace current document");
	gtk_combo_box_text_append (mw->output_combo, "replace-selection", "Replace current selection");
	gtk_combo_box_text_append (mw->output_combo, "insert",            "Insert at cursor position");
	gtk_combo_box_text_append (mw->output_combo, "new-document",      "Create new document");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->output_combo), "output-panel");
	gtk_widget_set_hexpand (GTK_WIDGET (mw->output_combo), TRUE);
	mw->app_combo = GTK_COMBO_BOX_TEXT (gtk_combo_box_text_new ());
	gtk_combo_box_text_append (mw->app_combo, "all",          "All documents");
	gtk_combo_box_text_append (mw->app_combo, "not-untitled", "All documents except untitled");
	gtk_combo_box_text_append (mw->app_combo, "local",        "Local files only");
	gtk_combo_box_text_append (mw->app_combo, "remote",       "Remote files only");
	gtk_combo_box_set_active_id (GTK_COMBO_BOX (mw->app_combo), "all");
	gtk_widget_set_hexpand (GTK_WIDGET (mw->app_combo), TRUE);
	mw->lang_entry = GTK_ENTRY (gtk_entry_new ());
	gtk_entry_set_placeholder_text (mw->lang_entry, "All languages (e.g. c, cpp, python3)");
	gtk_widget_set_hexpand (GTK_WIDGET (mw->lang_entry), TRUE);

	/* Languages 選択UI（Entry + ポップオーバー付きボタン） */
  GtkWidget *lang_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_widget_set_hexpand (lang_hbox, TRUE);

  mw->lang_entry = GTK_ENTRY (gtk_entry_new ());
  gtk_entry_set_placeholder_text (mw->lang_entry, "All languages (empty = all)");
  gtk_editable_set_editable (GTK_EDITABLE (mw->lang_entry), FALSE); /* 誤入力防止 */

  GtkWidget *lang_menu_btn = gtk_menu_button_new ();
  gtk_button_set_label (GTK_BUTTON (lang_menu_btn), "Select...");

  /* ポップオーバーの中身 */
  GtkWidget *popover = gtk_popover_new (lang_menu_btn);
  GtkWidget *pop_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  g_object_set (pop_vbox, "margin", 8, NULL);

  mw->all_langs_chk = GTK_TOGGLE_BUTTON (gtk_check_button_new_with_label ("All languages"));
  gtk_toggle_button_set_active (mw->all_langs_chk, TRUE);
  g_signal_connect (mw->all_langs_chk, "toggled", G_CALLBACK (on_all_langs_toggled), mw);

  GtkWidget *pop_scroll = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (pop_scroll), GTK_SHADOW_IN);
  gtk_widget_set_size_request (pop_scroll, 240, 260);

  mw->lang_list_box = GTK_LIST_BOX (gtk_list_box_new ());
  gtk_list_box_set_selection_mode (mw->lang_list_box, GTK_SELECTION_NONE);
  gtk_container_add (GTK_CONTAINER (pop_scroll), GTK_WIDGET (mw->lang_list_box));

  /* GtkSourceLanguageManager から全言語を取得してリストに追加 */
  GtkSourceLanguageManager *lm = gtk_source_language_manager_get_default ();
  const gchar * const *lang_ids = gtk_source_language_manager_get_language_ids (lm);
  if (lang_ids != NULL) {
      for (gint i = 0; lang_ids[i] != NULL; i++) {
          GtkSourceLanguage *lang = gtk_source_language_manager_get_language (lm, lang_ids[i]);
          if (lang == NULL || gtk_source_language_get_hidden (lang)) continue;

          const gchar *name = gtk_source_language_get_name (lang);
          g_autofree gchar *label_str = g_strdup_printf ("%s (%s)", name, lang_ids[i]);
          GtkWidget *chk = gtk_check_button_new_with_label (label_str);
          g_object_set_data_full (G_OBJECT (chk), "lang-id", g_strdup (lang_ids[i]), g_free);
          g_signal_connect (chk, "toggled", G_CALLBACK (on_lang_item_toggled), mw);

          gtk_list_box_insert (mw->lang_list_box, chk, -1);
      }
  }

  gtk_box_pack_start (GTK_BOX (pop_vbox), GTK_WIDGET (mw->all_langs_chk), FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (pop_vbox), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (pop_vbox), pop_scroll, TRUE, TRUE, 0);
  gtk_widget_show_all (pop_vbox);

  gtk_container_add (GTK_CONTAINER (popover), pop_vbox);
  gtk_menu_button_set_popover (GTK_MENU_BUTTON (lang_menu_btn), popover);

  gtk_box_pack_start (GTK_BOX (lang_hbox), GTK_WIDGET (mw->lang_entry), TRUE, TRUE, 0);
  gtk_box_pack_start (GTK_BOX (lang_hbox), lang_menu_btn, FALSE, FALSE, 0);

	gtk_grid_attach (GTK_GRID (opt_grid), gtk_label_new ("Save:"),          0, 0, 1, 1);
	gtk_grid_attach (GTK_GRID (opt_grid), GTK_WIDGET (mw->save_combo),     1, 0, 1, 1);
	gtk_grid_attach (GTK_GRID (opt_grid), gtk_label_new ("Input:"),         2, 0, 1, 1);
	gtk_grid_attach (GTK_GRID (opt_grid), GTK_WIDGET (mw->input_combo),    3, 0, 1, 1);
	gtk_grid_attach (GTK_GRID (opt_grid), gtk_label_new ("Output:"),        0, 1, 1, 1);
	gtk_grid_attach (GTK_GRID (opt_grid), GTK_WIDGET (mw->output_combo),   1, 1, 1, 1);
	gtk_grid_attach (GTK_GRID (opt_grid), gtk_label_new ("Applicability:"), 2, 1, 1, 1);
	gtk_grid_attach (GTK_GRID (opt_grid), GTK_WIDGET (mw->app_combo),      3, 1, 1, 1);

	gtk_grid_attach (GTK_GRID (opt_grid), gtk_label_new ("Languages:"),     0, 2, 1, 1);
	// gtk_grid_attach (GTK_GRID (opt_grid), GTK_WIDGET (mw->lang_entry),     1, 2, 3, 1);
  gtk_grid_attach (GTK_GRID (opt_grid), lang_hbox,                       1, 2, 3, 1);

	GtkWidget *save_btn = gtk_button_new_with_label ("Save Tool");
	gtk_style_context_add_class (gtk_widget_get_style_context (save_btn), "suggested-action");
	gtk_box_pack_start (GTK_BOX (right_vbox), top_grid, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (right_vbox), edit_label, FALSE, FALSE, 0); /* ← 追加 */
	gtk_box_pack_start (GTK_BOX (right_vbox), scroll_text, TRUE, TRUE, 0);
	gtk_box_pack_start (GTK_BOX (right_vbox), opt_grid, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (right_vbox), save_btn, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (hbox), left_vbox, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (hbox), right_vbox, TRUE, TRUE, 0);
	g_signal_connect (mw->list_box, "row-selected", G_CALLBACK (on_row_selected), mw);
	g_signal_connect (new_btn, "clicked", G_CALLBACK (on_new_clicked), mw);
	g_signal_connect (del_btn, "clicked", G_CALLBACK (on_delete_clicked), mw);
	g_signal_connect (save_btn, "clicked", G_CALLBACK (on_save_clicked), mw);
	g_object_set_data_full (G_OBJECT (hbox), "mw", mw, manager_widgets_free);
	reload_list (mw);
	return hbox;
}

/* =========================================================================
 • 	3. WindowActivatable & Configurable（実行エンジン）
 • ========================================================================= */
#define EXT_TOOLS_TYPE_PLUGIN (ext_tools_plugin_get_type ())
G_DECLARE_FINAL_TYPE (ExtToolsPlugin, ext_tools_plugin, EXT_TOOLS, PLUGIN, GObject)
struct _ExtToolsPlugin {
  GObject parent_instance;
  GeditWindow *window;
  GtkWidget *panel_box;      /* 下部パネル全体のコンテナ */
  GtkWidget *stop_btn;       /* 中止ボタン */
  GtkWidget *output_scroll;
  GtkWidget *output_view;
  GtkTextBuffer *output_buffer;
  TeplPanelItem *panel_item;
  GSubprocess *running_proc; /* 実行中のプロセス */
};

static void gedit_window_activatable_iface_init (GeditWindowActivatableInterface *iface);
static void peas_gtk_configurable_iface_init (PeasGtkConfigurableInterface *iface);
G_DEFINE_DYNAMIC_TYPE_EXTENDED (ExtToolsPlugin, ext_tools_plugin, G_TYPE_OBJECT, 0,
G_IMPLEMENT_INTERFACE_DYNAMIC (GEDIT_TYPE_WINDOW_ACTIVATABLE, gedit_window_activatable_iface_init)
G_IMPLEMENT_INTERFACE_DYNAMIC (PEAS_GTK_TYPE_CONFIGURABLE, peas_gtk_configurable_iface_init))
enum { PROP_WIN_0, PROP_WINDOW };

static void
append_output_text (ExtToolsPlugin *plugin, const gchar *text)
{
	if (plugin->output_buffer == NULL || text == NULL) return;
	GtkTextIter end;
	gtk_text_buffer_get_end_iter (plugin->output_buffer, &end);
	gtk_text_buffer_insert (plugin->output_buffer, &end, text, -1);
	if (plugin->output_view != NULL) {
		GtkTextMark *insert_mark = gtk_text_buffer_get_insert (plugin->output_buffer);
		gtk_text_buffer_get_end_iter (plugin->output_buffer, &end);
		gtk_text_buffer_move_mark (plugin->output_buffer, insert_mark, &end);
		gtk_text_view_scroll_mark_onscreen (GTK_TEXT_VIEW (plugin->output_view), insert_mark);
	}
}

/* リアルタイム読み取り用コンテキスト */
typedef struct {
	ExtToolsPlugin *plugin;
	GString *captured_out;
	gchar *output_mode;
} RunContext;

static void
run_context_free (RunContext *ctx)
{
	if (!ctx) return;
	g_clear_object (&ctx->plugin);
	if (ctx->captured_out) g_string_free (ctx->captured_out, TRUE);
	g_free (ctx->output_mode);
	g_free (ctx);
}

static void
read_stream_line_cb (GObject *source_object, GAsyncResult *res, gpointer user_data)
{
    GDataInputStream *stream = G_DATA_INPUT_STREAM (source_object);
    RunContext *ctx = (RunContext *)user_data;
    g_autoptr (GError) error = NULL;
    gsize length = 0;

    g_autofree gchar *line = g_data_input_stream_read_line_finish_utf8 (stream, res, &length, &error);

    if (line != NULL) {
        if (g_strcmp0 (ctx->output_mode, "output-panel") == 0) {
            append_output_text (ctx->plugin, line);
            append_output_text (ctx->plugin, "\n");
        } else {
            g_string_append (ctx->captured_out, line);
            g_string_append_c (ctx->captured_out, '\n');
        }
        g_data_input_stream_read_line_async (stream, G_PRIORITY_DEFAULT, NULL, read_stream_line_cb, ctx);
    } else {
        /* バッファ反映処理（output-panel 以外のモード時） */
        if (g_strcmp0 (ctx->output_mode, "output-panel") != 0 && ctx->captured_out->len > 0) {
            if (ctx->captured_out->str[ctx->captured_out->len - 1] == '\n') {
                g_string_truncate (ctx->captured_out, ctx->captured_out->len - 1);
            }

            GeditDocument *doc = gedit_window_get_active_document (ctx->plugin->window);
            if (g_strcmp0 (ctx->output_mode, "new-document") == 0) {
                GeditTab *tab = gedit_window_create_tab (ctx->plugin->window, TRUE);
                GeditDocument *new_doc = gedit_tab_get_document (tab);
                gtk_text_buffer_set_text (GTK_TEXT_BUFFER (new_doc), ctx->captured_out->str, -1);
            } else if (doc != NULL) {
                GtkTextBuffer *buf = GTK_TEXT_BUFFER (doc);
                gtk_text_buffer_begin_user_action (buf);
                if (g_strcmp0 (ctx->output_mode, "replace-document") == 0) {
                    gtk_text_buffer_set_text (buf, ctx->captured_out->str, -1);
                } else if (g_strcmp0 (ctx->output_mode, "replace-selection") == 0) {
                    GtkTextIter s, e;
                    if (gtk_text_buffer_get_selection_bounds (buf, &s, &e)) {
                        gtk_text_buffer_delete (buf, &s, &e);
                    }
                    gtk_text_buffer_insert_at_cursor (buf, ctx->captured_out->str, -1);
                } else if (g_strcmp0 (ctx->output_mode, "insert") == 0) {
                    gtk_text_buffer_insert_at_cursor (buf, ctx->captured_out->str, -1);
                }
                gtk_text_buffer_end_user_action (buf);
            }
        }
        g_object_unref (stream); /* ここでストリームの参照を解放 */
        run_context_free (ctx);
    }
}


static void
on_proc_wait_finished (GObject *source_object, GAsyncResult *res, gpointer user_data)
{
    GSubprocess *proc = G_SUBPROCESS (source_object);
    ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (user_data);
    g_autoptr (GError) error = NULL;

    /* 完了したプロセスが現在保持中のものと一致すればクリアし、Stopボタンを無効化 */
    if (plugin->running_proc == proc) {
        g_clear_object (&plugin->running_proc);
        if (plugin->stop_btn != NULL) {
            gtk_widget_set_sensitive (plugin->stop_btn, FALSE);
        }
    }

    if (g_subprocess_wait_finish (proc, res, &error)) {
        gint status = g_subprocess_get_exit_status (proc);
        g_autofree gchar *msg = g_strdup_printf ("\n[Done (exit code: %d)]\n", status);
        append_output_text (plugin, msg);
    } else {
        append_output_text (plugin, "\n[Error]\n");
    }
    g_object_unref (plugin);
}

static gboolean
check_applicability_and_lang (GeditDocument *doc, ToolConfig *cfg, gchar **reason_out)
{
	GtkSourceFile *file = doc ? gedit_document_get_file (doc) : NULL;
	GFile *location = file ? gtk_source_file_get_location (file) : NULL;

	/* 1. Applicability チェック */
	if (g_strcmp0 (cfg->applicability, "not-untitled") == 0 && location == NULL) {
		*reason_out = g_strdup ("Skipped: Tool does not apply to untitled documents.\n");
		return FALSE;
	}
	if (g_strcmp0 (cfg->applicability, "local") == 0 && (location == NULL || !g_file_is_native (location))) {
		*reason_out = g_strdup ("Skipped: Tool applies to local files only.\n");
		return FALSE;
	}
	if (g_strcmp0 (cfg->applicability, "remote") == 0 && (location == NULL || g_file_is_native (location))) {
		*reason_out = g_strdup ("Skipped: Tool applies to remote files only.\n");
		return FALSE;
	}

	/* 2. Languages チェック */
	if (cfg->languages != NULL && *cfg->languages != '\0') {
		GtkSourceLanguage *lang = doc ? gtk_source_buffer_get_language (GTK_SOURCE_BUFFER (doc)) : NULL;
		const gchar *lang_id = lang ? gtk_source_language_get_id (lang) : "plain";
		gboolean matched = FALSE;
		g_auto (GStrv) allowed = g_strsplit (cfg->languages, ",", -1);
		for (gint i = 0; allowed[i] != NULL; i++) {
			g_strstrip (allowed[i]);
			if (g_ascii_strcasecmp (allowed[i], lang_id) == 0) {
				matched = TRUE;
				break;
			}
		}
		if (!matched) {
			*reason_out = g_strdup_printf ("Skipped: Current language '%s' is not in [%s].\n", lang_id, cfg->languages);
			return FALSE;
		}
	}
	return TRUE;
}

static void
run_tool_action_cb (GSimpleAction *action, GVariant *parameter, gpointer user_data)
{
	ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (user_data);
	const gchar *script_name = g_variant_get_string (parameter, NULL);
	ToolConfig *cfg = load_tool_config (script_name);
	GeditDocument *doc = gedit_window_get_active_document (plugin->window);

  /* Applicability と Languages の事前判定 */
  g_autofree gchar *skip_reason = NULL;
  if (!check_applicability_and_lang (doc, cfg, &skip_reason)) {
      gtk_text_buffer_set_text (plugin->output_buffer, skip_reason, -1);
      g_action_group_change_action_state (G_ACTION_GROUP (plugin->window), "bottom-panel", g_variant_new_boolean (TRUE));
      TeplPanel *bottom_panel = gedit_window_get_bottom_panel (plugin->window);
      if (bottom_panel != NULL && plugin->panel_item != NULL) {
          tepl_panel_set_active (bottom_panel, plugin->panel_item);
      }
      tool_config_free (cfg);
      return;
  }

  /* 1. Save モードの実行（win.save / win.save-all アクションを発火） */
  if (g_strcmp0 (cfg->save_mode, "current") == 0 && doc != NULL) {
      g_action_group_activate_action (G_ACTION_GROUP (plugin->window), "save", NULL);
  } else if (g_strcmp0 (cfg->save_mode, "all") == 0) {
      g_action_group_activate_action (G_ACTION_GROUP (plugin->window), "save-all", NULL);
  }

  /* パネル初期化（output-panel モード時） */
  if (g_strcmp0 (cfg->output_mode, "output-panel") == 0) {
      gtk_text_buffer_set_text (plugin->output_buffer, "", 0);
      g_autofree gchar *header = g_strdup_printf ("$ Running %s ...\n", script_name);
      append_output_text (plugin, header);

      g_action_group_change_action_state (G_ACTION_GROUP (plugin->window), "bottom-panel", g_variant_new_boolean (TRUE));
      TeplPanel *bottom_panel = gedit_window_get_bottom_panel (plugin->window);
      if (bottom_panel != NULL && plugin->panel_item != NULL) {
          tepl_panel_set_active (bottom_panel, plugin->panel_item);
      }
  }

	/* 2. Input モードに応じた標準入力テキストの準備 */
	g_autofree gchar *stdin_text = NULL;
	if (doc != NULL && g_strcmp0 (cfg->input_mode, "nothing") != 0) {
		GtkTextBuffer *buf = GTK_TEXT_BUFFER (doc);
		GtkTextIter s, e;
		if (g_strcmp0 (cfg->input_mode, "document") == 0) {
			gtk_text_buffer_get_bounds (buf, &s, &e);
			stdin_text = gtk_text_buffer_get_text (buf, &s, &e, FALSE);
		} else if (g_strcmp0 (cfg->input_mode, "selection") == 0) {
		if (!gtk_text_buffer_get_selection_bounds (buf, &s, &e)) {
			gtk_text_buffer_get_bounds (buf, &s, &e);
		}
		stdin_text = gtk_text_buffer_get_text (buf, &s, &e, FALSE);
		} else if (g_strcmp0 (cfg->input_mode, "line") == 0) {
			GtkTextMark *mark = gtk_text_buffer_get_insert (buf);
			gtk_text_buffer_get_iter_at_mark (buf, &s, mark);
			gtk_text_iter_set_line_offset (&s, 0);
			e = s;
			if (!gtk_text_iter_ends_line (&e)) gtk_text_iter_forward_to_line_end (&e);
			stdin_text = gtk_text_buffer_get_text (buf, &s, &e, FALSE);
		} else if (g_strcmp0 (cfg->input_mode, "word") == 0) {
			GtkTextMark *mark = gtk_text_buffer_get_insert (buf);
			gtk_text_buffer_get_iter_at_mark (buf, &s, mark);
			e = s;
			if (!gtk_text_iter_starts_word (&s)) gtk_text_iter_backward_word_start (&s);
			if (!gtk_text_iter_ends_word (&e)) gtk_text_iter_forward_word_end (&e);
			stdin_text = gtk_text_buffer_get_text (buf, &s, &e, FALSE);
		}
	}
	GSubprocessFlags flags = G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_MERGE;
	if (stdin_text != NULL) flags |= G_SUBPROCESS_FLAGS_STDIN_PIPE;
	g_autoptr (GSubprocessLauncher) launcher = g_subprocess_launcher_new (flags);
	/* 環境変数のセット */
	g_autofree gchar *filepath = NULL;
	if (doc != NULL) {
		GtkSourceFile *file = gedit_document_get_file (doc);
		GFile *location = gtk_source_file_get_location (file);
		if (location != NULL) {
			filepath = g_file_get_path (location);
			g_autofree gchar *uri = g_file_get_uri (location);
			g_autofree gchar *scheme = g_file_get_uri_scheme (location);
			g_autofree gchar *basename = g_file_get_basename (location);
			g_autoptr (GFile) parent = g_file_get_parent (location);
			g_autofree gchar *dirname = parent ? g_file_get_path (parent) : NULL;
			if (filepath) g_subprocess_launcher_setenv (launcher, "GEDIT_CURRENT_DOCUMENT_PATH", filepath, TRUE);
			if (dirname)  g_subprocess_launcher_setenv (launcher, "GEDIT_CURRENT_DOCUMENT_DIR", dirname, TRUE);
			if (basename) g_subprocess_launcher_setenv (launcher, "GEDIT_CURRENT_DOCUMENT_NAME", basename, TRUE);
			if (scheme)   g_subprocess_launcher_setenv (launcher, "GEDIT_CURRENT_DOCUMENT_SCHEME", scheme, TRUE);
			if (uri)      g_subprocess_launcher_setenv (launcher, "GEDIT_CURRENT_DOCUMENT_URI", uri, TRUE);
			if (dirname)  g_subprocess_launcher_set_cwd (launcher, dirname);
		}
		const gchar *mime = gedit_document_get_mime_type (doc);
		if (mime) g_subprocess_launcher_setenv (launcher, "GEDIT_CURRENT_DOCUMENT_TYPE", mime, TRUE);
		GtkTextIter iter;
		GtkTextMark *insert_mark = gtk_text_buffer_get_insert (GTK_TEXT_BUFFER (doc));
		gtk_text_buffer_get_iter_at_mark (GTK_TEXT_BUFFER (doc), &iter, insert_mark);
		g_autofree gchar *line_str = g_strdup_printf ("%d", gtk_text_iter_get_line (&iter) + 1);
		g_subprocess_launcher_setenv (launcher, "GEDIT_CURRENT_LINE_NUMBER", line_str, TRUE);
		GtkTextIter sel_start, sel_end;
		if (gtk_text_buffer_get_selection_bounds (GTK_TEXT_BUFFER (doc), &sel_start, &sel_end)) {
		g_autofree gchar *sel_text = gtk_text_buffer_get_text (GTK_TEXT_BUFFER (doc), &sel_start, &sel_end, FALSE);
		g_subprocess_launcher_setenv (launcher, "GEDIT_SELECTED_TEXT", sel_text, TRUE);
		}
		GtkTextIter word_start = iter, word_end = iter;
		if (!gtk_text_iter_starts_word (&word_start)) gtk_text_iter_backward_word_start (&word_start);
		if (!gtk_text_iter_ends_word (&word_end)) gtk_text_iter_forward_word_end (&word_end);
		g_autofree gchar *word = gtk_text_buffer_get_text (GTK_TEXT_BUFFER (doc), &word_start, &word_end, FALSE);
		if (word && *word) g_subprocess_launcher_setenv (launcher, "GEDIT_CURRENT_WORD", word, TRUE);
	}
	g_autofree gchar *tools_dir = get_tools_dir ();
	g_autofree gchar *script_path = g_build_filename (tools_dir, script_name, NULL);

	const gchar *argv[] = { "stdbuf", "-oL", "/bin/bash", script_path, filepath ? filepath : "", NULL };

	g_autoptr (GError) error = NULL;
	GSubprocess *proc = g_subprocess_launcher_spawnv (launcher, argv, &error);

	if (proc == NULL) {
		append_output_text (plugin, error->message);
		tool_config_free (cfg);
		return;
	}

  /* 既存の実行中プロセスがあれば強制終了してから新しいプロセスを保持 */
  if (plugin->running_proc != NULL) {
      g_subprocess_force_exit (plugin->running_proc);
      g_clear_object (&plugin->running_proc);
  }
  plugin->running_proc = g_object_ref (proc);
  if (plugin->stop_btn != NULL) {
      gtk_widget_set_sensitive (plugin->stop_btn, TRUE);
  }

	/* 標準入力への書き込み */
	if (stdin_text != NULL) {
		GOutputStream *stdin_pipe = g_subprocess_get_stdin_pipe (proc);
		g_output_stream_write_all (stdin_pipe, stdin_text, strlen (stdin_text), NULL, NULL, NULL);
		g_output_stream_close (stdin_pipe, NULL, NULL);
	}
	RunContext *ctx = g_new0 (RunContext, 1);
	ctx->plugin = g_object_ref (plugin);
	ctx->captured_out = g_string_new (NULL);
	ctx->output_mode = g_strdup (cfg->output_mode);

  GInputStream *stdout_pipe = g_subprocess_get_stdout_pipe (proc);
  GDataInputStream *data_stream = g_data_input_stream_new (stdout_pipe);
  g_data_input_stream_set_newline_type (data_stream, G_DATA_STREAM_NEWLINE_TYPE_ANY);

  g_data_input_stream_read_line_async (data_stream, G_PRIORITY_DEFAULT, NULL, read_stream_line_cb, ctx);
  g_subprocess_wait_async (proc, NULL, on_proc_wait_finished, g_object_ref (plugin));

  g_object_unref (proc);
  tool_config_free (cfg);

}

static void
manage_tools_action_cb (GSimpleAction *action, GVariant *parameter, gpointer user_data)
{
	ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (user_data);
	GtkWidget *dialog = gtk_dialog_new_with_buttons (
	"Manage External Tools",
	GTK_WINDOW (plugin->window),
	GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
	"_Close", GTK_RESPONSE_CLOSE,
	NULL);
	GtkWidget *content = gtk_dialog_get_content_area (GTK_DIALOG (dialog));
	GtkWidget *manager_ui = create_manager_widget ();
	gtk_container_add (GTK_CONTAINER (content), manager_ui);
	gtk_widget_show_all (dialog);
	gtk_dialog_run (GTK_DIALOG (dialog));
	gtk_widget_destroy (dialog);
}

static GtkWidget *
ext_tools_plugin_create_configure_widget (PeasGtkConfigurable *configurable)
{
	return create_manager_widget ();
}

static void
peas_gtk_configurable_iface_init (PeasGtkConfigurableInterface *iface)
{
	iface->create_configure_widget = ext_tools_plugin_create_configure_widget;
}

static void
on_stop_clicked (GtkButton *btn, gpointer user_data)
{
    ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (user_data);
    if (plugin->running_proc != NULL) {
        g_subprocess_force_exit (plugin->running_proc);
        append_output_text (plugin, "\n[Terminated by user]\n");
        gtk_widget_set_sensitive (plugin->stop_btn, FALSE);
    }
}

static void
ext_tools_plugin_activate (GeditWindowActivatable *activatable)
{
    ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (activatable);

    GSimpleAction *run_action = g_simple_action_new ("run-ext-tool", G_VARIANT_TYPE_STRING);
    g_signal_connect (run_action, "activate", G_CALLBACK (run_tool_action_cb), plugin);
    g_action_map_add_action (G_ACTION_MAP (plugin->window), G_ACTION (run_action));
    g_object_unref (run_action);

    GSimpleAction *manage_action = g_simple_action_new ("manage-ext-tools", NULL);
    g_signal_connect (manage_action, "activate", G_CALLBACK (manage_tools_action_cb), plugin);
    g_action_map_add_action (G_ACTION_MAP (plugin->window), G_ACTION (manage_action));
    g_object_unref (manage_action);

    TeplPanel *bottom_panel = gedit_window_get_bottom_panel (plugin->window);
    if (bottom_panel != NULL) {
        /* 縦並びコンテナ（上部バー + 下部出力エリア） */
        plugin->panel_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);

        /* 上部ツールバー（右端に Stop ボタンを配置） */
        GtkWidget *toolbar = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
        g_object_set (toolbar, "margin-start", 6, "margin-end", 6, "margin-top", 2, NULL);

        GtkWidget *title_lbl = gtk_label_new ("Output:");
        gtk_box_pack_start (GTK_BOX (toolbar), title_lbl, FALSE, FALSE, 0);

        plugin->stop_btn = gtk_button_new_from_icon_name ("process-stop-symbolic", GTK_ICON_SIZE_BUTTON);
        gtk_button_set_label (GTK_BUTTON (plugin->stop_btn), "Stop");
        gtk_button_set_always_show_image (GTK_BUTTON (plugin->stop_btn), TRUE);
        gtk_widget_set_sensitive (plugin->stop_btn, FALSE); /* 初期状態は無効 */
        g_signal_connect (plugin->stop_btn, "clicked", G_CALLBACK (on_stop_clicked), plugin);
        gtk_box_pack_end (GTK_BOX (toolbar), plugin->stop_btn, FALSE, FALSE, 0);

        /* スクロール出力エリア */
        plugin->output_scroll = gtk_scrolled_window_new (NULL, NULL);
        plugin->output_view = gtk_text_view_new ();
        gtk_text_view_set_editable (GTK_TEXT_VIEW (plugin->output_view), FALSE);
        gtk_text_view_set_monospace (GTK_TEXT_VIEW (plugin->output_view), TRUE);
        plugin->output_buffer = gtk_text_view_get_buffer (GTK_TEXT_VIEW (plugin->output_view));
        gtk_container_add (GTK_CONTAINER (plugin->output_scroll), plugin->output_view);

        gtk_box_pack_start (GTK_BOX (plugin->panel_box), toolbar, FALSE, FALSE, 0);
        gtk_box_pack_start (GTK_BOX (plugin->panel_box), plugin->output_scroll, TRUE, TRUE, 0);
        gtk_widget_show_all (plugin->panel_box);

        plugin->panel_item = tepl_panel_item_new (
            plugin->panel_box,
            "ext-tools-output",
            "Tool Output",
            "utilities-terminal-symbolic",
            0);
        tepl_panel_add (bottom_panel, plugin->panel_item);
    }
}

static void
ext_tools_plugin_deactivate (GeditWindowActivatable *activatable)
{
    ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (activatable);
    g_action_map_remove_action (G_ACTION_MAP (plugin->window), "run-ext-tool");
    g_action_map_remove_action (G_ACTION_MAP (plugin->window), "manage-ext-tools");

    if (plugin->running_proc != NULL) {
        g_subprocess_force_exit (plugin->running_proc);
        g_clear_object (&plugin->running_proc);
    }

    TeplPanel *bottom_panel = gedit_window_get_bottom_panel (plugin->window);
    if (bottom_panel != NULL && plugin->panel_item != NULL) {
        tepl_panel_remove (bottom_panel, plugin->panel_item);
        g_clear_object (&plugin->panel_item);
        plugin->panel_box = NULL;
        plugin->stop_btn = NULL;
        plugin->output_scroll = NULL;
        plugin->output_view = NULL;
    }
}

static void
ext_tools_plugin_set_property (GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (object);
	if (prop_id == PROP_WINDOW) plugin->window = GEDIT_WINDOW (g_value_dup_object (value));
}

static void
ext_tools_plugin_get_property (GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (object);
	if (prop_id == PROP_WINDOW) g_value_set_object (value, plugin->window);
}

static void
ext_tools_plugin_dispose (GObject *object)
{
    ExtToolsPlugin *plugin = EXT_TOOLS_PLUGIN (object);
    g_clear_object (&plugin->running_proc);
    g_clear_object (&plugin->panel_item);
    g_clear_object (&plugin->window);
    G_OBJECT_CLASS (ext_tools_plugin_parent_class)->dispose (object);
}

static void
ext_tools_plugin_class_init (ExtToolsPluginClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);
	object_class->dispose = ext_tools_plugin_dispose;
	object_class->set_property = ext_tools_plugin_set_property;
	object_class->get_property = ext_tools_plugin_get_property;
	g_object_class_override_property (object_class, PROP_WINDOW, "window");
}
static void ext_tools_plugin_class_finalize (ExtToolsPluginClass *klass) {}
static void ext_tools_plugin_init (ExtToolsPlugin *plugin) {}
static void
gedit_window_activatable_iface_init (GeditWindowActivatableInterface *iface)
{
	iface->activate = ext_tools_plugin_activate;
	iface->deactivate = ext_tools_plugin_deactivate;
}

/* =========================================================================
 • 	4. プラグイン登録エントリポイント
 • ========================================================================= */
G_MODULE_EXPORT void
peas_register_types (PeasObjectModule *module)
{
	ext_tools_app_plugin_register_type (G_TYPE_MODULE (module));
	ext_tools_plugin_register_type (G_TYPE_MODULE (module));peas_object_module_register_extension_type (module,
	GEDIT_TYPE_APP_ACTIVATABLE, EXT_TOOLS_TYPE_APP_PLUGIN);
	peas_object_module_register_extension_type (module,
	GEDIT_TYPE_WINDOW_ACTIVATABLE, EXT_TOOLS_TYPE_PLUGIN);
	peas_object_module_register_extension_type (module,
	PEAS_GTK_TYPE_CONFIGURABLE, EXT_TOOLS_TYPE_PLUGIN);
}




