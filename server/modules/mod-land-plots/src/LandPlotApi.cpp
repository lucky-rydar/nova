// Requests of the Nova addon and the replies to them, see NovaProtocol.h. They arrive as addon
// whispers of a player to themselves, handled on the world thread while no map updates. Nothing
// the client sends is trusted.

#include "LandPlotApi.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureData.h"
#include "DataMap.h"
#include "GameTime.h"
#include "Item.h"
#include "LandDeed.h"
#include "LandPlotMgr.h"
#include "LandPlotRules.h"
#include "NovaProtocol.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "PlaceableObjects.h"
#include "Player.h"
#include "PlayerScript.h"
#include "StringConvert.h"
#include "StringFormat.h"
#include "Util.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace LandPlots
{
    namespace
    {
        constexpr std::string_view PREFIX = "NOVA\t";
        constexpr char const* STATE_KEY = "mod-land-plots-nova";
        constexpr uint32 NPC_BEACON = 900002;
        constexpr uint32 NPC_MAP_MARKER = 900001;
        constexpr float CLERK_DISTANCE = 15.0f;
        constexpr uint32 REQUESTS_PER_SECOND = 30;
        constexpr std::size_t MAX_SPAWN_RECORDS = 5000;

        // What the server knows about one player's addon. Lives on the Player object.
        struct ApiState : DataMap::Base
        {
            bool Hello = false;
            Nova::Reassembler Frames;
            ObjectGuid Clerk;               // who opened the registry window
            uint64 WindowStart = 0;         // of the request limit
            uint32 Requests = 0;
        };

        struct Reply
        {
            bool ok = true;
            std::string message;
            Nova::Record extra;
            Nova::Message records;
        };

        Reply Fail(std::string message)
        {
            return { false, std::move(message), {}, {} };
        }

        Reply Done(std::string message = "")
        {
            return { true, std::move(message), {}, {} };
        }

        // Pushes can also be sent while maps update, hence the atomic.
        std::atomic<uint32> nextMsgId{ 0 };

        // False if the message is too large for the protocol.
        bool Send(Player* player, Nova::Message const& message)
        {
            std::vector<std::string> const frames = Nova::Chunk(Nova::Serialize(message), nextMsgId++,
                Nova::MAX_REPLY_PARTS);
            for (std::string const& frame : frames)
            {
                WorldPacket data;
                ChatHandler::BuildChatPacket(data, CHAT_MSG_WHISPER, LANG_ADDON, player, player,
                    std::string(PREFIX) + frame);
                player->SendDirectMessage(&data);
            }

            return !frames.empty();
        }

        void Push(Player* player, Nova::Record head)
        {
            head.insert(head.begin() + 1, "0");    // request id
            Send(player, { head });
        }

        std::optional<uint32> ToNumber(std::string const& text)
        {
            Optional<uint32> const value = Acore::StringTo<uint32>(text);
            if (!value)
                return std::nullopt;

            return *value;
        }

        std::string Yards(double value)
        {
            return std::to_string(std::lround(value));
        }

        bool IsGameMasterAccount(Player const* player)
        {
            return player->GetSession()->GetSecurity() >= SEC_GAMEMASTER;
        }

        Plot const* FindPlot(std::string const& id)
        {
            std::optional<uint32> const number = ToNumber(id);
            return number ? sLandPlotMgr->GetPlot(*number) : nullptr;
        }

        Reply Hello(Player* player, Nova::Record const& /*args*/)
        {
            player->CustomData.GetDefault<ApiState>(STATE_KEY)->Hello = true;
            Reply reply = Done();
            reply.extra = { IsGameMasterAccount(player) ? "1" : "0" };
            return reply;
        }

        Reply Plots(Player* player, Nova::Record const& /*args*/)
        {
            std::set<uint32> const carried = GetCarriedDeedPlots();
            Reply reply = Done();
            for (auto const& [id, plot] : sLandPlotMgr->GetPlots())
            {
                bool const sold = IsPlotSold(id);
                bool const mine = sold && HoldsDeed(player, id);
                bool const frozen = sold && !mine && !carried.count(id);
                std::string corners = FormatCorners(plot.corners);
                reply.records.push_back({ std::to_string(id), plot.name, std::to_string(plot.mapId),
                    sold ? "1" : "0", mine ? "1" : "0", frozen ? "1" : "0", std::to_string(plot.price),
                    std::move(corners), Yards(plot.sign.x), Yards(plot.sign.y) });
            }

            return reply;
        }

        Reply Buy(Player* player, Nova::Record const& args)
        {
            ApiState* state = player->CustomData.GetDefault<ApiState>(STATE_KEY);
            Creature const* clerk = state->Clerk ? ObjectAccessor::GetCreature(*player, state->Clerk) : nullptr;
            if (!player->IsAlive() || !clerk || !player->IsWithinDistInMap(clerk, CLERK_DISTANCE))
                return Fail("You must be next to the Land Registry Clerk.");

            Plot const* plot = FindPlot(args[0]);
            if (!plot)
                return Fail("No such plot.");

            DeedResult const result = BuyPlot(player, *plot);
            return result.ok ? Done(result.message) : Fail(result.message);
        }

        Reply Objects(Player* player, Nova::Record const& args)
        {
            Plot const* plot = FindPlot(args[0]);
            if (!plot)
                return Fail("No such plot.");

            if (!CanManagePlot(player, plot->id))
                return Fail("Only the holder of the deed may do this.");

            // Nearest first, objects on other maps last.
            std::vector<std::pair<float, PlacedObject const*>> found;
            for (PlacedObject const* object : GetPlotObjects(plot->id))
                found.emplace_back(object->mapId == player->GetMapId() ? player->GetExactDist2d(&object->pos) : -1.0f,
                    object);

            std::stable_sort(found.begin(), found.end(), [](auto const& a, auto const& b)
            {
                return std::make_tuple(a.first < 0, a.first) < std::make_tuple(b.first < 0, b.first);
            });

            Reply reply = Done();
            for (auto const& [distance, object] : found)
                reply.records.push_back({ std::to_string(object->id), object->placeable->name,
                    object->placeable->creature ? "1" : "0", distance < 0 ? "-1" : Yards(distance) });

            return reply;
        }

        Reply Act(Player* player, Nova::Record const& args)
        {
            static std::map<std::string_view, ObjectAction> const actions =
            {
                { "forward", ObjectAction::Forward }, { "back", ObjectAction::Back },
                { "left", ObjectAction::Left }, { "right", ObjectAction::Right },
                { "up", ObjectAction::Up }, { "down", ObjectAction::Down },
                { "turnleft", ObjectAction::TurnLeft }, { "turnright", ObjectAction::TurnRight },
                { "bring", ObjectAction::Bring }, { "pickup", ObjectAction::PickUp }
            };

            std::optional<uint32> const objectId = ToNumber(args[0]);
            auto const action = actions.find(args[1]);
            std::optional<uint32> const step = ToNumber(args[2]);
            if (!objectId || action == actions.end() || !step || !*step || *step > OBJECT_STEPS)
                return Fail("Bad request.");

            std::string const refusal = ActOnObject(player, *objectId, action->second, *step - 1);
            return refusal.empty() ? Done() : Fail(refusal);
        }

        Reply Where(Player* player, Nova::Record const& /*args*/)
        {
            Reply reply = Done();
            reply.extra = { std::to_string(player->GetMapId()),
                Acore::StringFormat("{:.1f}", player->GetPositionX()),
                Acore::StringFormat("{:.1f}", player->GetPositionY()) };
            return reply;
        }

        // The error of a plot check, with the buildings that are in the way.
        Reply FailCheck(PlotCheck const& check)
        {
            Reply reply = Fail(check.error);
            for (OutsideObject const& object : check.outside)
                reply.records.push_back({ std::to_string(object.id), object.name, Yards(object.x),
                    Yards(object.y) });

            return reply;
        }

        Reply CheckPlot(Player* /*player*/, Nova::Record const& args)
        {
            std::optional<uint32> const plotId = ToNumber(args[0]);
            std::optional<uint32> const mapId = ToNumber(args[1]);
            if (!plotId || !mapId)
                return Fail("Bad request.");

            PlotCheck const check = sLandPlotMgr->CheckPlot(*plotId, *mapId, ParseCorners(args[2]));
            return check.error.empty() ? Done() : FailCheck(check);
        }

        Reply SavePlot(Player* /*player*/, Nova::Record const& args)
        {
            std::optional<uint32> const plotId = ToNumber(args[0]);
            std::optional<uint32> const mapId = ToNumber(args[2]);
            std::wstring wide;
            if (!plotId || !mapId || !Utf8toWStr(args[1], wide))
                return Fail("Bad request.");

            PlotSave const result = sLandPlotMgr->SavePlot(*plotId, args[1], *mapId, ParseCorners(args[3]));
            if (!result.check.error.empty())
                return FailCheck(result.check);

            Reply reply = Done(result.message);
            reply.extra = { std::to_string(result.plotId) };
            return reply;
        }

        Reply DeletePlot(Player* /*player*/, Nova::Record const& args)
        {
            std::optional<uint32> const plotId = ToNumber(args[0]);
            if (!plotId || (args[1] != "0" && args[1] != "1"))
                return Fail("Bad request.");

            PlotDelete const result = sLandPlotMgr->DeletePlot(*plotId, args[1] == "1");
            if (result.ok)
                return Done(result.message);

            Reply reply = Fail(result.message);
            if (result.needForce)
                reply.extra = { "needforce" };

            return reply;
        }

        Reply DeedGrant(Player* player, Nova::Record const& args)
        {
            Plot const* plot = FindPlot(args[0]);
            Player* target = ChatHandler(player->GetSession()).getSelectedPlayerOrSelf();
            if (!plot || !target)
                return Fail("No such plot.");

            DeedResult const result = GrantDeed(target, *plot);
            ChatHandler(target->GetSession()).SendSysMessage(result.message);
            std::string const message = target == player ? result.message
                : Acore::StringFormat("{}: {}", target->GetName(), result.message);
            return result.ok ? Done(message) : Fail(message);
        }

        Reply Items(Player* /*player*/, Nova::Record const& /*args*/)
        {
            Reply reply = Done();
            for (Placeable const& placeable : GetPlaceables())
                reply.records.push_back({ std::to_string(placeable.itemId), placeable.name });

            return reply;
        }

        Reply Give(Player* player, Nova::Record const& args)
        {
            std::optional<uint32> const itemId = ToNumber(args[0]);
            Placeable const* placeable = itemId ? FindPlaceable(*itemId) : nullptr;
            if (!placeable)
                return Fail("That is not in the catalogue.");

            ItemPosCountVec dest;
            if (player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, placeable->itemId, 1) != EQUIP_ERR_OK)
                return Fail("Make room in your bags first.");

            Item* item = player->StoreNewItem(dest, placeable->itemId, true);
            if (!item)
                return Fail("The item could not be created.");

            player->SendNewItem(item, 1, true, false);
            return Done(Acore::StringFormat("You got: {}.", placeable->name));
        }

        // A part of one map: y between right and left, x between bottom and top.
        struct Area
        {
            uint32 map;
            float left, right, top, bottom;

            [[nodiscard]] bool Has(CreatureData const& data) const
            {
                return data.mapid == map && data.posY >= right && data.posY <= left
                    && data.posX >= bottom && data.posX <= top;
            }
        };

        std::optional<Area> ToArea(Nova::Record const& args)
        {
            std::optional<uint32> const map = ToNumber(args[0]);
            float values[4];
            for (std::size_t i = 0; i < 4; ++i)
            {
                Optional<float> const value = Acore::StringTo<float>(args[i + 1]);
                if (!value || !std::isfinite(*value))
                    return std::nullopt;

                values[i] = *value;
            }

            if (!map)
                return std::nullopt;

            return Area{ *map, values[0], values[1], values[2], values[3] };
        }

        Reply MobList(Player* /*player*/, Nova::Record const& args)
        {
            std::optional<Area> const area = ToArea(args);
            if (!area)
                return Fail("Bad request.");

            std::map<uint32, uint32> counts;
            for (auto const& [spawnId, data] : sObjectMgr->GetAllCreatureData())
                if (data.id != NPC_BEACON && data.id != NPC_MAP_MARKER && area->Has(data))
                    ++counts[data.id];

            std::vector<std::pair<CreatureTemplate const*, uint32>> found;
            for (auto const& [entry, count] : counts)
                if (CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(entry))
                    found.emplace_back(creature, count);

            std::stable_sort(found.begin(), found.end(),
                [](auto const& a, auto const& b) { return a.first->Name < b.first->Name; });

            Reply reply = Done();
            for (auto const& [creature, count] : found)
                reply.records.push_back({ std::to_string(creature->Entry), creature->Name,
                    std::to_string(creature->minlevel), std::to_string(creature->maxlevel),
                    std::to_string(count) });

            return reply;
        }

        Reply MobSpawns(Player* /*player*/, Nova::Record const& args)
        {
            std::optional<Area> const area = ToArea(args);
            std::optional<uint32> const entry = ToNumber(args[5]);
            if (!area || !entry)
                return Fail("Bad request.");

            Reply reply = Done();
            for (auto const& [spawnId, data] : sObjectMgr->GetAllCreatureData())
            {
                if (data.id != *entry || !area->Has(data))
                    continue;

                reply.records.push_back({ Yards(data.posX), Yards(data.posY) });
                if (reply.records.size() >= MAX_SPAWN_RECORDS)
                    break;
            }

            return reply;
        }

        struct Operation
        {
            bool gameMaster;
            std::size_t args;
            Reply (*handle)(Player*, Nova::Record const&);
        };

        std::map<std::string_view, Operation> const operations =
        {
            { "HELLO",       { false, 0, Hello } },
            { "PLOTS",       { false, 0, Plots } },
            { "BUY",         { false, 1, Buy } },
            { "OBJECTS",     { false, 1, Objects } },
            { "ACT",         { false, 3, Act } },
            { "WHERE",       { true, 0, Where } },
            { "PLOT_CHECK",  { true, 3, CheckPlot } },
            { "PLOT_SAVE",   { true, 4, SavePlot } },
            { "PLOT_DELETE", { true, 2, DeletePlot } },
            { "DEED_GRANT",  { true, 1, DeedGrant } },
            { "ITEMS",       { true, 0, Items } },
            { "GIVE",        { true, 1, Give } },
            { "MOB_LIST",    { false, 5, MobList } },
            { "MOB_SPAWNS",  { false, 6, MobSpawns } }
        };

        Reply Dispatch(Player* player, ApiState& state, std::string const& op, Nova::Record const& args)
        {
            uint64 const now = GameTime::GetGameTimeMS().count();
            if (now - state.WindowStart >= IN_MILLISECONDS)
            {
                state.WindowStart = now;
                state.Requests = 0;
            }

            if (++state.Requests > REQUESTS_PER_SECOND)
                return Fail("Too many requests.");

            auto const itr = operations.find(op);
            if (itr == operations.end())
                return Fail("Unknown request.");

            Operation const& operation = itr->second;
            if (operation.gameMaster && !IsGameMasterAccount(player))
                return Fail("Only a Game Master may do this.");

            if (op != "HELLO" && !sLandPlotMgr->IsEnabled())
                return Fail("Land plots are disabled.");

            if (args.size() < operation.args)
                return Fail("Bad request.");

            return operation.handle(player, args);
        }

        void Receive(Player* player, std::string_view frame)
        {
            ApiState* state = player->CustomData.GetDefault<ApiState>(STATE_KEY);
            std::optional<std::string> const payload = state->Frames.Add(frame, GameTime::GetGameTimeMS().count());
            if (!payload)
                return;

            std::optional<Nova::Message> const message = Nova::Parse(*payload);
            if (!message || message->front().size() < 2)
                return;

            Nova::Record const& head = message->front();
            std::string const& op = head[0];
            std::string const& requestId = head[1];
            if (op.size() > 32 || !ToNumber(requestId))
                return;

            Reply reply = Dispatch(player, *state, op, { head.begin() + 2, head.end() });

            Nova::Record first = { op, requestId, reply.ok ? "ok" : "err", reply.message };
            first.insert(first.end(), reply.extra.begin(), reply.extra.end());
            reply.records.insert(reply.records.begin(), first);
            if (!Send(player, reply.records))
                Send(player, { { op, requestId, "err", "The answer is too large." } });
        }

        void Open(Player* player, Nova::Record head)
        {
            ApiState const* state = player->CustomData.Get<ApiState>(STATE_KEY);
            if (!state || !state->Hello)
                ChatHandler(player->GetSession()).SendSysMessage("You need the Nova addon to use this.");

            Push(player, std::move(head));
        }
    }

    void NotifyPlotsChanged()
    {
        for (auto const& [guid, player] : ObjectAccessor::GetPlayers())
        {
            ApiState const* state = player->CustomData.Get<ApiState>(STATE_KEY);
            if (state && state->Hello && player->IsInWorld())
                Push(player, { "PLOTS_CHANGED" });
        }
    }

    void OpenRegistry(Player* player, Creature* clerk)
    {
        player->CustomData.GetDefault<ApiState>(STATE_KEY)->Clerk = clerk->GetGUID();
        Open(player, { "OPEN", "registry" });
    }

    void OpenSign(Player* player, uint32 plotId)
    {
        Open(player, { "OPEN", "sign", std::to_string(plotId) });
    }

    void OpenDeed(Player* player, uint32 plotId)
    {
        Open(player, { "OPEN", "deed", std::to_string(plotId) });
    }
}

class land_plots_api : public PlayerScript
{
public:
    land_plots_api() : PlayerScript("land_plots_api", { PLAYERHOOK_CAN_PLAYER_USE_PRIVATE_CHAT }) { }

    // Called by Player::Whisper; false keeps the message from being delivered.
    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 language, std::string& msg, Player* receiver) override
    {
        if (type != CHAT_MSG_WHISPER || language != uint32(LANG_ADDON) || receiver != player
            || !std::string_view(msg).starts_with(LandPlots::PREFIX))
            return true;

        LandPlots::Receive(player, std::string_view(msg).substr(LandPlots::PREFIX.size()));
        return false;
    }
};

void AddLandPlotApiScripts()
{
    new land_plots_api();
}
