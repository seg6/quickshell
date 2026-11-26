#include "plugin.hpp"
#include <algorithm>

#include <qvector.h> // NOLINT (what??)

#include "generation.hpp"

static QVector<QsEnginePlugin*> plugins; // NOLINT

void QsEnginePlugin::registerPlugin(QsEnginePlugin& plugin) { plugins.push_back(&plugin); }

namespace {

// Drops plugins that do not apply, then orders the rest so every plugin comes
// after the plugins it depends on. Otherwise registration order is kept.
void sortPlugins() {
	plugins.removeIf([](QsEnginePlugin* plugin) { return !plugin->applies(); });

	QVector<QsEnginePlugin*> sorted;
	auto remaining = plugins;

	while (!remaining.isEmpty()) {
		auto placed = false;

		for (auto i = 0; i != remaining.size(); ++i) {
			auto* plugin = remaining.at(i);
			auto dependencies = plugin->dependencies();

			auto blocked = std::ranges::any_of(remaining, [&](QsEnginePlugin* other) {
				return other != plugin && dependencies.contains(other->name());
			});

			if (blocked) continue;

			sorted.push_back(plugin);
			remaining.removeAt(i);
			placed = true;
			break;
		}

		// Dependency cycle. Keep the rest in registration order.
		if (!placed) {
			sorted.append(remaining);
			break;
		}
	}

	plugins = sorted;
}

} // namespace

void QsEnginePlugin::preinitPluginsOnly() {
	sortPlugins();

	for (QsEnginePlugin* plugin: plugins) {
		plugin->preinit();
	}
}

void QsEnginePlugin::initPlugins() {
	sortPlugins();

	for (QsEnginePlugin* plugin: plugins) {
		plugin->preinit();
	}

	for (QsEnginePlugin* plugin: plugins) {
		plugin->init();
	}

	for (QsEnginePlugin* plugin: plugins) {
		plugin->registerTypes();
	}
}

void QsEnginePlugin::runConstructGeneration(EngineGeneration& generation) {
	for (QsEnginePlugin* plugin: plugins) {
		plugin->constructGeneration(generation);
	}
}

void QsEnginePlugin::runOnReload() {
	for (QsEnginePlugin* plugin: plugins) {
		plugin->onReload();
	}
}
