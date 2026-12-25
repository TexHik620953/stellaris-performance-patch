#include "timer.hpp"
#include "steam.hpp"
#include "cores.hpp"
#include <cstdlib>
#include <elf.h>
#include <gtk/gtk.h>
Timer timer;
GtkWidget *game, *mode, *status, *button, *cores;
void show(const std::string &text) {
  if (!text.empty())
    gtk_label_set_text(GTK_LABEL(status), text.c_str());
  gtk_button_set_label(GTK_BUTTON(button),
                       timer.running ? "Cancel" : "Measure 120 days");
}
fs::path selected(GtkWidget *picker) {
  gchar *p = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(picker));
  fs::path f = p ? p : "";
  g_free(p);
  return f;
}
void launch() {
  if (timer.running)
    return show("Cancel the measurement first");
  auto exe = selected(game);
  if (exe.filename() != "stellaris" || access(exe.c_str(), X_OK))
    return show("Select the native stellaris executable");
  auto env = g_get_environ();
  int i = gtk_combo_box_get_active(GTK_COMBO_BOX(mode));
  if (i > 0) {
    if (!getuid() || getenv("LD_PRELOAD")) {
      g_strfreev(env);
      return show("Run unprivileged without LD_PRELOAD");
    }
    const char *names[] = {"", "libjemalloc.so.2", "libtcmalloc_minimal.so.4",
                           "libmimalloc.so.2"};
    fs::path lib;
    for (auto dir : {"/usr/lib/x86_64-linux-gnu", "/usr/lib64", "/usr/lib"}) {
      auto p = fs::path(dir) / names[i];
      Elf64_Ehdr h{};
      if (std::ifstream(p, std::ios::binary).read((char *)&h, sizeof h) &&
          h.e_machine == EM_X86_64 && h.e_ident[EI_CLASS] == ELFCLASS64) {
        lib = p;
        break;
      }
    }
    if (lib.empty()) {
      g_strfreev(env);
      return show(std::string("Missing system library: ") + names[i]);
    }
    env = g_environ_setenv(env, "LD_PRELOAD", lib.c_str(), TRUE);
  }
  char name[] = "./stellaris";
  char *argv[] = {name, nullptr};
  bool limit = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(cores));
  auto mask = physicalCores();
  if (limit && !CPU_COUNT(&mask)) {
    g_strfreev(env);
    return show("No usable SMT pairs. Select Standard.");
  }
  GSpawnChildSetupFunc setup = +[](gpointer data) {
    sched_setaffinity(0, sizeof(CoreMask), static_cast<CoreMask *>(data));
  };
  GPid pid = 0;
  GError *error = nullptr;
  if (!g_spawn_async(exe.parent_path().c_str(), argv, env, G_SPAWN_DEFAULT,
                     limit ? setup : nullptr, &mask, &pid, &error)) {
    show(error->message);
    g_error_free(error);
  } else {
    const char *labels[] = {"standard", "jemalloc", "tcmalloc", "mimalloc"};
    timer.requested = labels[i < 0 ? 0 : i];
    CoreMask actual{};
    if (limit && (sched_getaffinity(pid, sizeof actual, &actual) ||
                  !CPU_EQUAL(&actual, &mask))) {
      timer.requested = "unverified";
      show("Launch requested; CPU affinity could not be verified.");
    } else {
      if (limit)
        timer.requested += "+cores";
      show("Launch requested. Load a save and pause.");
    }
  }
  g_strfreev(env);
}
int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  auto w = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(w), "Stellaris Performance Patch | Linux");
  gtk_window_set_default_size(GTK_WINDOW(w), 500, 340);
  auto box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(box), 20);
  gtk_container_add(GTK_CONTAINER(w), box);
  auto add = [&](GtkWidget *x) {
    gtk_box_pack_start(GTK_BOX(box), x, FALSE, FALSE, 0);
    return x;
  };
  add(gtk_label_new(
      "1. Select stellaris and a launch mode (Steam must be running)"));
  game = add(gtk_file_chooser_button_new("Select stellaris",
                                         GTK_FILE_CHOOSER_ACTION_OPEN));
  timer.history = fs::path(g_get_user_data_dir()) /
                  "stellaris-performance-patch/results.csv";
  for (auto rel : {".local/share/Steam", ".steam/steam",
                   ".var/app/com.valvesoftware.Steam/data/Steam"}) {
    auto path = discover(fs::path(g_get_home_dir()) / rel);
    if (!path.empty()) {
      gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(game), path.c_str());
      break;
    }
  }
  mode = add(gtk_combo_box_text_new());
  for (auto s : {"Standard", "jemalloc (experimental)",
                 "TCMalloc (experimental)", "mimalloc 2 (experimental)"})
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode), s);
  gtk_combo_box_set_active(GTK_COMBO_BOX(mode), 0);
  cores = add(gtk_check_button_new_with_label(
      "One logical CPU per physical core (experimental)"));
  auto mask = physicalCores();
  gtk_widget_set_sensitive(cores, CPU_COUNT(&mask) > 0);
  auto run = add(gtk_button_new_with_label("Launch Stellaris"));
  add(gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
  add(gtk_label_new("2. With Tick Monitor enabled, select game.log if needed"));
  auto log = add(gtk_file_chooser_button_new("Select game.log",
                                             GTK_FILE_CHOOSER_ACTION_OPEN));
  auto file = fs::path(g_get_user_data_dir()) /
              "Paradox Interactive/Stellaris/logs/game.log";
  gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(log), file.c_str());
  button = add(gtk_button_new_with_label("Measure 120 days"));
  status = add(gtk_label_new("Ready"));
  auto history = add(gtk_button_new_with_label("Open results folder"));
  g_signal_connect(history, "clicked", G_CALLBACK(+[](GtkButton *, gpointer) {
                     auto dir = timer.history.parent_path();
                     if (g_mkdir_with_parents(dir.c_str(), 0700))
                       return show("Cannot create results folder");
                     auto uri =
                         g_filename_to_uri(dir.c_str(), nullptr, nullptr);
                     if (!uri || !gtk_show_uri_on_window(
                                     nullptr, uri, GDK_CURRENT_TIME, nullptr))
                       show("Cannot open results folder");
                     g_free(uri);
                   }),
                   nullptr);
  gtk_label_set_line_wrap(GTK_LABEL(status), TRUE);
  g_signal_connect(run, "clicked",
                   G_CALLBACK(+[](GtkButton *, gpointer) { launch(); }),
                   nullptr);
  g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkButton *, gpointer l) {
                     show(timer.running ? timer.stop("Stopped")
                                        : timer.begin(selected(GTK_WIDGET(l))));
                   }),
                   log);
  g_timeout_add(
      50,
      +[](gpointer) -> gboolean {
        if (timer.running)
          show(timer.tick());
        return TRUE;
      },
      nullptr);
  g_signal_connect(w, "destroy", G_CALLBACK(gtk_main_quit), nullptr);
  gtk_widget_show_all(w);
  gtk_main();
}
