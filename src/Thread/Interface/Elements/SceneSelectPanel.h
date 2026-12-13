#pragma once
namespace Thread::Interface
{
    class SceneHUD;

    class SceneSelectPanel final
    {
      public:
        void Open(SceneHUD& a_hud);
        void Close();
        void Render(SceneHUD& a_hud);
        void RebuildEntries(SceneHUD& a_hud);
        void RebuildFilter();

      private:
        struct SceneEntry
        {
            std::string id;
            std::string name;
            std::string packageName;
            std::string author;
            std::string tags;
            std::string annotations;
            std::string plugin;       // Dwemer: pult - registry file of the package
            bool compatible{ true };  // Dwemer: pult - false: library scene this thread cannot play (shown greyed)
            bool isActive{ false };
            char annotBuf[256]{};
        };

        void OnSceneSelected(SceneHUD& a_hud, const std::string& a_sceneId);
        void OnAnnotationSave(SceneEntry& a_entry);

        static bool MatchesFilter(const SceneEntry& a_entry, std::string_view a_filter);

        std::vector<SceneEntry> _entries;
        char _searchBuffer[128]{};
        int _hoveredIndex{ -1 };
        float _infoCardY{ 0.0f };

        std::vector<int> _filteredIndices;

        // Dwemer: pult - library chips (pult mode only)
        void RenderPultChips(SceneHUD& a_hud, float a_width);
        bool _compatibleOnly{ true };
        int _sort{ 0 };  // 0 name, 1 package, 2 recent
        bool _pultMode{ false };
    };
}
