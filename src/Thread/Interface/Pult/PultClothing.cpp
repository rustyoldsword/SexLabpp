#include "PultClothing.h"

#include "Registry/Define/Sex.h"
#include "Registry/Util/Wardrobe.h"
#include "Thread/Interface/SceneHUD.h"

namespace Thread::Interface::Pult
{
    namespace
    {
        bool IsMale(RE::Actor* a_actor)
        {
            return Registry::GetSex(a_actor) == Registry::Sex::Male;
        }
    }

    void PultClothing::ToggleKeepHeels(SceneHUD& a_hud)
    {
        _keepHeels = !_keepHeels;
        // actors our Undress already stripped follow the lock at once; nobody else is touched
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;
        auto* wardrobe = Registry::Wardrobe::GetSingleton();
        for (auto* actor : inst->GetActors())
            wardrobe->SetKeepHeels(actor, _keepHeels);
    }

    void PultClothing::Undress(SceneHUD& a_hud, bool a_male)
    {
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;
        auto* wardrobe = Registry::Wardrobe::GetSingleton();
        for (auto* actor : inst->GetActors()) {
            if (actor && IsMale(actor) == a_male)
                wardrobe->UndressAllRules(actor, _keepHeels);
        }
    }

    void PultClothing::Dress(SceneHUD& a_hud, bool a_male)
    {
        auto* inst = a_hud.GetThreadInstance();
        if (!inst)
            return;
        auto* wardrobe = Registry::Wardrobe::GetSingleton();
        for (auto* actor : inst->GetActors()) {
            if (actor && IsMale(actor) == a_male)
                wardrobe->DressAllRules(actor);
        }
    }
}
