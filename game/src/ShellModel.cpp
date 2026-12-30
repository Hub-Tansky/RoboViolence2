#include "ShellModel.h"

#include "AssetRegistry.h"
#include "GameVar.h"
#include "dko.h"
#include "gl_state.h"

#include <map>
#include <string>

namespace
{
	std::map<std::string, unsigned int> s_models; // asset id to DKO model, 0 when it did not load

	unsigned int model(const std::string& id)
	{
		const auto it = s_models.find(id);
		if (it != s_models.end())
			return it->second;
		return s_models[id] = bv2::assetKnown(id.c_str()) ? dkoLoadFile(bv2::assetPath(id.c_str())) : 0;
	}

	const char* mountId(int weaponID)
	{
		switch (weaponID)
		{
			case WEAPON_BAZOOKA:
				return "models/mounts/bazooka";
			case WEAPON_CHAIN_GUN:
				return "models/mounts/chaingun";
			case WEAPON_DUAL_MACHINE_GUN:
				return "models/mounts/dualmachinegun";
			case WEAPON_FLAME_THROWER:
				return "models/mounts/flamethrower";
			case WEAPON_PHOTON_RIFLE:
				return "models/mounts/photonrifle";
			case WEAPON_SHOTGUN:
				return "models/mounts/shotgun";
			case WEAPON_SMG:
				return "models/mounts/smg";
			case WEAPON_SNIPER:
				return "models/mounts/sniper";
			default:
				return nullptr;
		}
	}
}

namespace bv2
{
	bool drawShell(const skins::Shell& shell, skins::Finish finish, float radius)
	{
		const unsigned int id = model(skins::shellId(shell, finish));
		if (!id)
			return false;
		const float scale = radius / 50.0f; // the shells are modelled with a radius of 50 DKO units
		glPushMatrix();
		glScalef(scale, scale, scale);
		dkoRender(id);
		glPopMatrix();
		return true;
	}

	bool drawMount(int weaponID, const float grip[3])
	{
		const char* const name = mountId(weaponID);
		const unsigned int id = name ? model(name) : 0;
		if (!id)
			return false;
		dkoTintMaterial("Grip", grip);
		dkoRender(id);
		dkoTintMaterial(nullptr, nullptr);
		return true;
	}

	void releaseShellModels()
	{
		for (auto& entry : s_models)
			if (entry.second)
				dkoDeleteModel(&entry.second);
		s_models.clear();
	}
}
