// Copyright (c) 2026 Alexander Zvenigorodsky. MIT License. See LICENSE.
//////////////////////////////////////////////////////////////////////////////////////////////////
// The only translation unit in Loom that includes crow. See HttpServer.h for why that matters.
//
// Warning level is relaxed for this file alone (CMakeLists.txt, set_source_files_properties) so the
// vendored headers do not force the whole project off /Wall /WX.
//////////////////////////////////////////////////////////////////////////////////////////////////

#include "http/HttpServer.h"

#include "core/ActivityMeter.h"
#include "core/LoomTime.h"
#include "codec/JotJson.h"
#include "mcp/McpHandler.h"
#include "persist/Importer.h"
#include "persist/Purge.h"
#include "persist/Undo.h"
#include "web/Dashboard.h"
#include "web/MobilePage.h"
#include "web/FontAssets.h"
#include "web/IconAssets.h"

#include "vendor/crow/crow.h"

#include <atomic>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace
{
    //--------------------------------------------------------------------------------------------
    // error_code -> HTTP status. The single place the mapping lives; every route defers to it, so
    // a new error code cannot end up meaning different things on different routes.
    //--------------------------------------------------------------------------------------------
    int StatusFor(const std::error_code& ec)
    {
        switch (LoomErrorOf(ec))
        {
        case eLoomErr::kOK:              return 200;
        case eLoomErr::kNotFound:        return 404;
        case eLoomErr::kNameInUse:       return 409;
        case eLoomErr::kConflict:        return 409;
        case eLoomErr::kInvalidArgument: return 400;
        case eLoomErr::kEmptyJot:        return 400;
        case eLoomErr::kTooLarge:        return 413;
        case eLoomErr::kReadOnly:        return 403;
        }
        return 500;
    }

    crow::response Fail(const std::error_code& ec)
    {
        crow::response res(StatusFor(ec), JOTJSON::ErrorToJson(ec.message()));
        res.set_header("Content-Type", "application/json; charset=utf-8");
        return res;
    }

    crow::response Fail(int nStatus, const std::string& sMessage)
    {
        crow::response res(nStatus, JOTJSON::ErrorToJson(sMessage));
        res.set_header("Content-Type", "application/json; charset=utf-8");
        return res;
    }

    crow::response Ok(std::string sBody)
    {
        crow::response res(200, std::move(sBody));
        res.set_header("Content-Type", "application/json; charset=utf-8");
        return res;
    }

    //--------------------------------------------------------------------------------------------
    // Query-string helpers. Crow gives repeated params back as a list, which is exactly the shape
    // ?tag=a&tag=b needs - repeating a parameter beats nesting a syntax inside one.
    //--------------------------------------------------------------------------------------------
    std::string ParamOr(const crow::request& req, const char* pName, const std::string& sDefault = "")
    {
        const char* p = req.url_params.get(pName);
        return p ? std::string(p) : sDefault;
    }

    std::vector<std::string> ParamList(const crow::request& req, const char* pName)
    {
        std::vector<std::string> v;
        for (const std::string& s : req.url_params.get_list(pName, false))
        {
            if (!s.empty())
                v.push_back(s);
        }
        return v;
    }

    // Same, but gathers several spellings of one filter. REST grew the singular `tag=` and MCP the
    // plural `tags`; agents reach for whichever they saw last, so accept both rather than making
    // the two interfaces disagree over an "s".
    std::vector<std::string> ParamListAny(const crow::request& req,
                                          std::initializer_list<const char*> names)
    {
        std::vector<std::string> v;
        for (const char* pName : names)
        {
            // Both spellings of a repeated parameter: ?tag=a&tag=b and ?tag[]=a&tag[]=b. crow reads
            // them through separate paths, and accepting a name in validation while reading only
            // one path would drop the filter and return everything - the bug this all exists to fix.
            for (bool bBrackets : { false, true })
            {
                for (const std::string& s : req.url_params.get_list(pName, bBrackets))
                {
                    if (!s.empty())
                        v.push_back(s);
                }
            }
        }
        return v;
    }

    // Returns the first query parameter the caller does not recognize, or empty if all are known.
    //
    // WHY THIS EXISTS: crow silently drops a parameter nobody asks for, so `?tags=todo` used to
    // return the ENTIRE store - the filter vanished and the request degraded into an unfiltered
    // browse that looks exactly like success. A filter that matches nothing must not answer with
    // everything. Failing loudly on an unknown name is the only way the caller finds out.
    std::string UnknownParam(const crow::request& req, std::initializer_list<const char*> allowed)
    {
        for (std::string sKey : req.url_params.keys())
        {
            // ?tag[]=a is the bracketed spelling of a repeated parameter; validate the base name.
            if (sKey.size() > 2 && sKey.compare(sKey.size() - 2, 2, "[]") == 0)
                sKey.resize(sKey.size() - 2);

            bool bKnown = false;
            for (const char* pName : allowed)
            {
                if (sKey == pName) { bKnown = true; break; }
            }
            if (!bKnown)
                return sKey;
        }
        return std::string();
    }

    size_t ParamSize(const crow::request& req, const char* pName, size_t nDefault)
    {
        const char* p = req.url_params.get(pName);
        if (!p)
            return nDefault;
        char* pEnd = nullptr;
        const unsigned long long n = std::strtoull(p, &pEnd, 10);
        return (pEnd == p) ? nDefault : static_cast<size_t>(n);
    }

    bool ParamFlag(const crow::request& req, const char* pName)
    {
        const char* p = req.url_params.get(pName);
        if (!p)
            return false;
        const std::string s(p);
        return s == "1" || s == "true" || s == "yes" || s.empty();
    }

    int64_t ParamI64(const crow::request& req, const char* pName, int64_t nDefault)
    {
        const char* p = req.url_params.get(pName);
        if (!p)
            return nDefault;
        char* pEnd = nullptr;
        const long long n = std::strtoll(p, &pEnd, 10);
        return (pEnd == p) ? nDefault : static_cast<int64_t>(n);
    }

    //--------------------------------------------------------------------------------------------
    // The origin a REMOTE machine should use to reach this server: "http://<addr>:<port>".
    //
    // The dashboard cannot work this out for itself, and that is the whole reason this exists.
    // location.origin is only ever whatever the browser was pointed at, and on the machine running
    // loom that is usually localhost - so the agent brief, which is built in the page, would hand
    // every other machine an address that resolves to its own loopback. Only the server knows
    // where it actually is, so it says so once, at startup, and /stats carries it to the page.
    //
    // A concrete --bind IS the answer already; there is nothing to discover. A wildcard bind means
    // "every interface", which is not an address anyone can be given, so ask the routing table
    // which source address this machine would use to reach the outside world. UDP connect() sends
    // no packets - it only selects a route - so this touches the network stack, not the network.
    //--------------------------------------------------------------------------------------------
    std::string ResolveAdvertisedOrigin(const HttpConfig& config)
    {
        std::string sHost = config.msBind;
        if (sHost.empty() || sHost == "0.0.0.0" || sHost == "::" || sHost == "*")
        {
            // Last resort. A machine with no route out still answers on loopback, and a brief
            // saying localhost is at least true for the agent running on this box.
            sHost = "127.0.0.1";

            asio::io_context     io;
            asio::ip::udp::socket sock(io);
            asio::error_code     ec;
            // TEST-NET-1 (RFC 5737): reserved for documentation, so it is guaranteed never to be
            // a real destination - which is safe precisely because nothing is ever sent to it.
            sock.connect(asio::ip::udp::endpoint(asio::ip::make_address("192.0.2.1"), 9), ec);
            if (!ec)
            {
                const asio::ip::udp::endpoint local = sock.local_endpoint(ec);
                if (!ec && !local.address().is_unspecified())
                    sHost = local.address().to_string();
            }
        }
        // An IPv6 literal has to be bracketed or the port reads as another group of the address.
        if (sHost.find(':') != std::string::npos)
            sHost = "[" + sHost + "]";
        return "http://" + sHost + ":" + std::to_string(config.mnPort);
    }
}


//====================================================================================================
// ActivityTap - one line of bookkeeping per request, feeding core/ActivityMeter.h.
//
// A MIDDLEWARE for the same reason AclGuard is: a meter that only counts the routes somebody
// remembered to instrument is worse than no meter, because the number still looks like a total.
// after_handle sees the response body after the handler has filled it in, which is the only point
// at which "bytes out" is a fact rather than a prediction.
//
// DECLARED AHEAD OF AclGuard, and that ordering is load-bearing. Crow runs before_handle in
// declaration order and, when a middleware completes the response itself, unwinds after_handle
// only through the middlewares it had already entered. Registered first, this one therefore still
// counts the requests AclGuard refuses - which are precisely the requests an operator most wants
// to see on the graph. Registered second, a machine hammering a service it is not allowed to talk
// to would show up as perfect silence.
//====================================================================================================

struct ActivityTap
{
    struct context {};

    ActivityMeter* mpMeter = nullptr;

    void before_handle(crow::request&, crow::response&, context&) {}

    void after_handle(crow::request& req, crow::response& res, context&)
    {
        if (!mpMeter)
            return;

        mpMeter->Record(SurfaceFor(req.url, req.get_header_value("X-Loom-Client")),
                        req.body.size(), res.body.size(), res.code);
    }
};


//====================================================================================================
// AclGuard - the address allow list, enforced ahead of routing.
//
// A MIDDLEWARE AND NOT A LINE IN EVERY HANDLER. The token check is the latter, and it shows why:
// it is repeated verbatim in eighteen places and every new route has to remember it. Fine when the
// consequence of forgetting is an open read; not fine when the consequence is that the address list
// the operator turned on silently does not cover the route added after it. before_handle runs for
// everything crow can route, including the dashboard, the icons and /health.
//
// /health IS GATED TOO, deliberately. It is exempt from the token because a health check that needs
// a credential is one more thing that can wrongly report the service down - but that argument is
// about credentials, not about reachability. An address that is not allowed to talk to Loom should
// not be able to confirm Loom is here.
//====================================================================================================

struct AclGuard
{
    struct context {};

    IpAcl* mpAcl = nullptr;

    void before_handle(crow::request& req, crow::response& res, context&)
    {
        if (!mpAcl || mpAcl->Allows(req.remote_ip_address))
            return;

        // Says which address was refused, and nothing else. The caller already knows their own
        // address, so this leaks nothing - and without it the only symptom of a mistyped rule is a
        // service that has silently stopped answering.
        res.code = 403;
        res.set_header("Content-Type", "application/json");
        res.body = JOTJSON::ErrorToJson("address " + req.remote_ip_address +
                                        " is not on this server's access list");
        res.end();
    }

    void after_handle(crow::request&, crow::response&, context&) {}
};


//====================================================================================================

struct HttpServer::Impl
{
    Ops&                 mOps;
    JotStore&            mStore;
    HttpConfig           mConfig;
    Journal*             mpJournal = nullptr;
    IpAcl&               mAcl;
    History*             mpHistory = nullptr;
    WatchList&           mWatch;
    Watcher*             mpWatcher = nullptr;
    RunLedger*           mpLedger  = nullptr;
    JotStatus*       mpJotStatus = nullptr;
    const TriageClient*  mpResolver      = nullptr;
    McpHandler           mMcp;
    SnapshotConfig       mSnapConfig;
    crow::App<ActivityTap, AclGuard>  mApp;
    ActivityMeter        mActivity;
    std::atomic<bool>    mbStopping{ false };
    // Resolved once, here, and not per request: the answer cannot change while we are bound, and
    // a wildcard bind makes it a routing-table lookup that has no business being on a hot path.
    std::string          msOrigin;

    Impl(Ops& ops, JotStore& store, const HttpConfig& config,
         Journal* pJournal, const SnapshotConfig& snapConfig, IpAcl& acl, History* pHistory,
         WatchList& watch, Watcher* pWatcher, RunLedger* pLedger, JotStatus* pJotStatus,
         const TriageClient* pResolver)
        : mOps(ops), mStore(store), mConfig(config), mpJournal(pJournal), mAcl(acl),
          mpHistory(pHistory), mWatch(watch), mpWatcher(pWatcher), mpLedger(pLedger),
          mpJotStatus(pJotStatus),
          mpResolver(pResolver),
          mMcp(ops, store, pHistory, pJournal), mSnapConfig(snapConfig),
          msOrigin(ResolveAdvertisedOrigin(config))
    {
        // The middleware instances are owned by the app, so they are wired here rather than
        // constructed with a reference.
        mApp.get_middleware<AclGuard>().mpAcl     = &mAcl;
        mApp.get_middleware<ActivityTap>().mpMeter = &mActivity;
    }

    // The purge request file sits beside the snapshot. Derived rather than passed so there is one
    // definition of "the data directory" and it is the one persistence already uses.
    std::string DataDir() const
    {
        const size_t nSlash = mSnapConfig.msPath.find_last_of("/\\");
        return nSlash == std::string::npos ? std::string(".") : mSnapConfig.msPath.substr(0, nSlash);
    }

    NameTables Names() const
    {
        NameTables names;
        mStore.SnapshotNames(names);
        return names;
    }

    // Empty token means no auth. Constant-time comparison is not warranted here - this is a LAN
    // shared secret, not a password hash, and the timing channel leaks nothing an attacker on the
    // same network could not get more easily.
    bool Authorized(const crow::request& req) const
    {
        if (mConfig.msToken.empty())
            return true;

        const std::string sHeader = req.get_header_value("Authorization");
        const std::string sExpect = "Bearer " + mConfig.msToken;
        return sHeader == sExpect;
    }

    void BuildQuerySpec(const crow::request& req, Ops::QuerySpec& spec) const
    {
        spec.msText   = ParamOr(req, "q");
        spec.mTags    = ParamListAny(req, { "tag", "tags" });
        spec.mNotTags = ParamListAny(req, { "notag", "notags", "not_tag", "not_tags" });
        spec.msEditor = ParamOr(req, "editor");
        spec.msName   = ParamOr(req, "name");
        spec.msSince  = ParamOr(req, "since");
        spec.msUntil  = ParamOr(req, "until");
        spec.msLink   = ParamOr(req, "link");
        spec.msOrder  = ParamOr(req, "order");
        spec.mnLimit  = ParamSize(req, "limit", 0);
        spec.mnOffset = ParamSize(req, "offset", 0);
        spec.mbPrefix = ParamFlag(req, "prefix");
    }

    void Routes()
    {
        //------------------------------------------------------------------------------------
        // Reads
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/jots").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            // Every parameter this route understands. A misspelling here used to silently widen
            // the result set to the whole store instead of narrowing it.
            const std::string sBad = UnknownParam(req, {
                "q", "tag", "tags", "notag", "notags", "not_tag", "not_tags",
                "editor", "name", "since", "until", "link", "order",
                "limit", "offset", "prefix", "verbose", "brief" });
            if (!sBad.empty())
                return Fail(400, "unknown query parameter '" + sBad + "'");

            Ops::QuerySpec spec;
            BuildQuerySpec(req, spec);

            Query query;
            if (std::error_code ec = mOps.BuildQuery(spec, query))
                return Fail(ec);

            SearchResultSet results;
            if (std::error_code ec = mOps.Search(query, results))
                return Fail(ec);

            return Ok(JOTJSON::SearchToJson(results, Names(), ParamFlag(req, "verbose"),
                                             ParamFlag(req, "brief")));
        });

        CROW_ROUTE(mApp, "/jots/<int>").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req, int64_t nID)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            Jot jot;
            if (std::error_code ec = mOps.Get(nID, jot))
                return Fail(ec);

            return Ok(JOTJSON::ToJson(Flatten(jot, Names()), ParamFlag(req, "verbose")));
        });

        CROW_ROUTE(mApp, "/jots/by-name/<string>").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req, const std::string& sName)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            Jot jot;
            if (std::error_code ec = mOps.GetByName(sName, jot))
                return Fail(ec);

            return Ok(JOTJSON::ToJson(Flatten(jot, Names()), ParamFlag(req, "verbose")));
        });

        CROW_ROUTE(mApp, "/jots/<int>/links").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req, int64_t nID)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            std::vector<Jot> vJots;
            if (std::error_code ec = mOps.Links(nID, ParamSize(req, "depth", 1), vJots))
                return Fail(ec);

            return Ok(JOTJSON::JotListToJson(vJots, Names(), ParamFlag(req, "verbose")));
        });

        //------------------------------------------------------------------------------------
        // Writes
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/jots").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            JotInput input;
            std::string sError;
            if (!JOTJSON::ParseInput(req.body, input, sError))
                return Fail(400, sError);

            // AFTER the parse, never from it. `editor` is whoever the caller says they are; this is
            // where the connection actually came from, and the two are stored side by side so the
            // history log records "claude wrote this, from 192.168.1.30" rather than only the half
            // anybody can type. See Jot::msOrigin.
            input.msOrigin = req.remote_ip_address;

            AddResult result;
            // ?upsert=1 keys on the slug and updates in place. Kept opt-in so a plain POST can
            // never silently overwrite a memory somebody wrote by hand.
            const std::error_code ec = ParamFlag(req, "upsert")
                ? mOps.Upsert(input, ParamI64(req, "expect_updated", 0), result)
                : mOps.Add(input, result);

            if (ec)
                return Fail(ec);

            crow::response res(result.mbCreated ? 201 : 200,
                JOTJSON::MutationToJson(result, Names(), ParamFlag(req, "verbose")));
            res.set_header("Content-Type", "application/json; charset=utf-8");
            return res;
        });

        CROW_ROUTE(mApp, "/jots/<int>").methods(crow::HTTPMethod::Patch)
        ([this](const crow::request& req, int64_t nID)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            JotInput patch;
            std::string sError;
            if (!JOTJSON::ParseInput(req.body, patch, sError))
                return Fail(400, sError);
            patch.msOrigin = req.remote_ip_address;

            AddResult result;
            // expect_updated is the multi-agent guard: pass the value you last saw and a
            // concurrent edit comes back 409 instead of silently losing one of the two writes.
            const std::error_code ec =
                mOps.Update(nID, patch, ParamI64(req, "expect_updated", 0), result);
            if (ec)
                return Fail(ec);

            return Ok(JOTJSON::MutationToJson(result, Names(), ParamFlag(req, "verbose")));
        });

        CROW_ROUTE(mApp, "/jots/<int>").methods(crow::HTTPMethod::Delete)
        ([this](const crow::request& req, int64_t nID)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            if (std::error_code ec = mOps.Delete(nID))
                return Fail(ec);

            return Ok("{\"deleted\":true}");
        });

        //------------------------------------------------------------------------------------
        // Tags
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/tags").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            std::vector<TagStat> vTags;
            mOps.ListTags(vTags, ParamFlag(req, "reserved"));
            return Ok(JOTJSON::TagsToJson(vTags));
        });

        CROW_ROUTE(mApp, "/tags/similar").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            std::vector<TagCluster> vClusters;
            mOps.TagClusters(vClusters);
            return Ok(JOTJSON::ClustersToJson(vClusters));
        });

        CROW_ROUTE(mApp, "/tags/merge").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            auto body = crow::json::load(req.body);
            if (!body || !body.has("from") || !body.has("to"))
                return Fail(400, "expected {\"from\":[...],\"to\":\"...\"}");

            std::vector<std::string> vFrom;
            for (const auto& entry : body["from"])
                vFrom.push_back(entry.s());

            size_t   nChanged = 0;
            uint64_t nTxnID   = 0;
            if (std::error_code ec = mOps.MergeTags(vFrom, body["to"].s(), nChanged, nTxnID))
                return Fail(ec);

            crow::json::wvalue out;
            out["changed"] = nChanged;
            // The whole rewrite as one handle, for POST /history/restore {"txn":N,"undo":true}.
            // Omitted when there is no history log, so the page cannot offer an undo that would
            // find nothing to undo.
            if (nTxnID != 0)
                out["txn"] = nTxnID;
            return Ok(out.dump());
        });

        //------------------------------------------------------------------------------------
        // Service
        //------------------------------------------------------------------------------------

        //------------------------------------------------------------------------------------
        // MCP - Streamable HTTP transport.
        //
        // A POST carries one JSON-RPC message (or a batch) and gets a plain JSON response. The
        // spec also allows answering with an SSE stream; that only earns its complexity for a
        // server with messages of its own to push, and Loom has none.
        //
        // A notification produces no response body at all, which is 202 Accepted rather than an
        // empty 200 - the difference matters to a strict client.
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/mcp").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            const std::string sResponse = mMcp.Handle(req.body, req.remote_ip_address,
                                                    req.get_header_value("User-Agent"));
            if (sResponse.empty())
                return crow::response(202);

            crow::response res(200, sResponse);
            res.set_header("Content-Type", "application/json; charset=utf-8");
            return res;
        });

        // GET on the endpoint is how a client opens a server-to-client SSE stream. Loom never
        // initiates messages, so it declines - which the spec explicitly permits.
        CROW_ROUTE(mApp, "/mcp").methods(crow::HTTPMethod::Get)
        ([]()
        {
            return Fail(405, "this MCP server does not open server-initiated streams");
        });

        // The dashboard. Served from the same origin as the API, which is what lets the page call
        // it with no CORS configuration and no separate static server.
        CROW_ROUTE(mApp, "/").methods(crow::HTTPMethod::Get)
        ([]()
        {
            crow::response res(200, std::string(LoomDashboardHtml()));
            res.set_header("Content-Type", "text/html; charset=utf-8");
            return res;
        });

        // The phone page and its manifest - see web/MobilePage.h. Same origin as the API, for the
        // same reason as the dashboard.
        CROW_ROUTE(mApp, "/m").methods(crow::HTTPMethod::Get)
        ([]()
        {
            crow::response res(200, std::string(LoomMobileHtml()));
            res.set_header("Content-Type", "text/html; charset=utf-8");
            return res;
        });

        CROW_ROUTE(mApp, "/m/manifest.webmanifest").methods(crow::HTTPMethod::Get)
        ([]()
        {
            crow::response res(200, std::string(LoomMobileManifest()));
            res.set_header("Content-Type", "application/manifest+json");
            return res;
        });

        // Icon art for the dashboard itself - see web/IconAssets.h for why these are embedded
        // base64 rather than files on disk. Small is the favicon and header mark; full is used
        // only by the About panel, so it is fetched on demand rather than on every page load.
        CROW_ROUTE(mApp, "/icon.png").methods(crow::HTTPMethod::Get)
        ([]()
        {
            const auto& png = LoomIconSmallPng();
            crow::response res(200, std::string(reinterpret_cast<const char*>(png.data()), png.size()));
            res.set_header("Content-Type", "image/png");
            return res;
        });

        CROW_ROUTE(mApp, "/icon-full.png").methods(crow::HTTPMethod::Get)
        ([]()
        {
            const auto& png = LoomIconFullPng();
            crow::response res(200, std::string(reinterpret_cast<const char*>(png.data()), png.size()));
            res.set_header("Content-Type", "image/png");
            return res;
        });

        // Fonts for the Obsidian palette - see web/FontAssets.h. The bytes never change for the
        // life of the binary, so the browser may keep them; a restart that ships a new font is
        // rare enough that a week of staleness is the right trade for not refetching 140KB.
        CROW_ROUTE(mApp, "/fonts/geist.woff2").methods(crow::HTTPMethod::Get)
        ([]()
        {
            const auto& font = LoomGeistSansWoff2();
            crow::response res(200, std::string(reinterpret_cast<const char*>(font.data()), font.size()));
            res.set_header("Content-Type", "font/woff2");
            res.set_header("Cache-Control", "public, max-age=604800");
            return res;
        });

        CROW_ROUTE(mApp, "/fonts/geist-mono.woff2").methods(crow::HTTPMethod::Get)
        ([]()
        {
            const auto& font = LoomGeistMonoWoff2();
            crow::response res(200, std::string(reinterpret_cast<const char*>(font.data()), font.size()));
            res.set_header("Content-Type", "font/woff2");
            res.set_header("Cache-Control", "public, max-age=604800");
            return res;
        });

        CROW_ROUTE(mApp, "/health").methods(crow::HTTPMethod::Get)
        ([]()
        {
            // Deliberately unauthenticated: a health check that needs a credential is one more
            // thing that can wrongly report the service as down.
            return Ok("{\"ok\":true}");
        });

        CROW_ROUTE(mApp, "/stats").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            PersistStats persist;
            if (mpJournal)
                mpJournal->FillStats(persist);

            std::optional<TriageStats> triage;
            if (mpLedger)
                triage = mpLedger->Stats(mpWatcher && mpWatcher->IsBreakerOpen(),
                                        mpWatcher ? mpWatcher->ConsecutiveFailures() : 0,
                                        mpWatcher && mpWatcher->IsBudgetExceeded(),
                                        mpWatcher ? mpWatcher->RunsThisProcess() : 0);

            // "Needs attention" - unprocessed jots plus watched files sitting with unread growth.
            // Same definition as the dashboard's own attention card (web/Dashboard.h's
            // isUnprocessed/openAttention), computed here instead so it is exact - a full store
            // count via mnMatched, not the client's newest-200 sample - and available to any caller
            // of /stats, not just the dashboard.
            Query query;
            query.mTags   = { "status:unprocessed" };
            query.mnLimit = 1;   // only mnMatched is read; nothing here wants the jots themselves
            SearchResultSet results;
            JOTJSON::AttentionStats attention;
            if (!mOps.Search(query, results))
                attention.mnUnprocessedJots = results.mnMatched;
            for (const WatchStatus& file : mWatch.Resolve())
                if (file.mbPending)
                    ++attention.mnPendingFiles;

            // Reachable() re-probes only once per cache window (persist/JotStatus.h) - most
            // calls here are a mutex lock and a stale-check, not a socket.
            std::optional<JOTJSON::JotStats> jot;
            if (mpJotStatus)
            {
                JOTJSON::JotStats j;
                j.mbReachable = mpJotStatus->Reachable();
                j.mnCheckedUS = mpJotStatus->CheckedAtUS();
                jot = j;
            }

            // Cheap: a handful of atomic loads, no socket and no lock - see
            // TriageClient::Stats. Safe to do on the request thread for the same reason the
            // Watcher guardrail flags above are.
            std::optional<ResolverStats> resolver;
            if (mpResolver)
                resolver = mpResolver->Stats();

            return Ok(JOTJSON::StatsToJson(mOps.Stats(), persist, msOrigin,
                                           !mConfig.msToken.empty(),
                                           triage ? &*triage : nullptr, &attention,
                                           jot ? &*jot : nullptr,
                                           resolver ? &*resolver : nullptr));
        });

        //------------------------------------------------------------------------------------
        // Agents share the feed observed by the MCP transport.
        CROW_ROUTE(mApp, "/agents").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            asio::error_code ec;
            const auto host = asio::ip::host_name(ec);
            auto res = Ok(mMcp.Agents().Snapshot(mpHistory, mpWatcher ? mpWatcher->TriageStartUS() : 0,
                           ParamSize(req, "after", 0), ParamSize(req, "since", 0), ParamI64(req, "epoch", 0), host));
            res.set_header("Cache-Control", "no-store");
            return res;
        });

        CROW_ROUTE(mApp, "/agents").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            std::string response;
            const auto error = mMcp.Agents().Report(req.body, req.remote_ip_address, response);
            return error.empty() ? Ok(response) : Fail(400, error);
        });

        // Activity - how this process is being used, as opposed to what is in the store.
        //
        // SEPARATE FROM /stats rather than another block inside it, for two reasons that both
        // come down to shape. /stats is a status page polled every fifteen seconds; this is a
        // graph polled as often as every second, and folding them together would mean re-running
        // the store query and the attention tally sixty times a minute to draw a line. And the payload is
        // an ARRAY OF SAMPLES, which is a different kind of answer from the flat scalars /stats
        // is made of - see core/ActivityMeter.h.
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/activity").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            const std::string sBad = UnknownParam(req, { "seconds", "step" });
            if (!sBad.empty())
                return Fail(400, "unknown query parameter '" + sBad + "'");

            const int64_t nNowUS = LOOMTIME::NowMicros();

            // Two minutes of one-second buckets by default. The ring holds thirty minutes; a caller
            // who wants a wider span asks for it, and asks for a coarser step with it, so the
            // response stays a few hundred rows whatever the span - the dashboard's 30-minute view
            // is 180 ten-second buckets, not 1800 rows re-sent every ten seconds.
            //
            // Window() clamps both rather than failing, because the useful answer to ?seconds=99999
            // is "everything I have", not an error about a constant the caller has no way to know.
            // The response then says what it actually returned (window.seconds, window.step).
            std::vector<ActivitySample> vSamples;
            size_t nStep = ParamSize(req, "step", 1);
            if (nStep == 0)                              nStep = 1;
            if (nStep > ActivityMeter::kMaxStepSeconds)  nStep = ActivityMeter::kMaxStepSeconds;
            const size_t nSeconds = ParamSize(req, "seconds", 120);
            mActivity.Window(nSeconds, vSamples, nNowUS, nStep);

            const ActivityTotals totals = mActivity.Totals();

            crow::json::wvalue session;
            session["started_at"]   = totals.mnStartedUS;
            session["started"]      = LOOMTIME::FormatUS(totals.mnStartedUS);
            session["uptime_s"]     = (nNowUS - totals.mnStartedUS) / LOOMTIME::kMicrosPerSecond;
            session["requests"]     = totals.mnRequests;
            session["errors"]       = totals.mnErrors;
            session["bytes_in"]     = totals.mnBytesIn;
            session["bytes_out"]    = totals.mnBytesOut;
            session["peak_rps"]     = totals.mnPeakPerSecond;
            if (totals.mnLastRequestUS != 0)
                session["last_request_at"] = totals.mnLastRequestUS;

            // Broken out per front door rather than summed, same argument as the resolver/triage
            // split in /stats: "an agent called" and "the page refreshed" are not units of the
            // same quantity, and a total invites adding them up as though they were.
            crow::json::wvalue by;
            for (size_t n = 0; n < kCountedSurfaces; ++n)
            {
                crow::json::wvalue one;
                one["requests"]  = totals.mnRequestsBy[n];
                one["bytes_in"]  = totals.mnBytesInBy[n];
                one["bytes_out"] = totals.mnBytesOutBy[n];
                by[SurfaceName(static_cast<eSurface>(n))] = std::move(one);
            }
            session["by_surface"] = std::move(by);

            // Short keys, and the only place in Loom that abbreviates them: this array is up to
            // a few hundred entries long and is fetched once a second, so the field names are a real share
            // of the bytes this endpoint is itself being measured by. "req" is the per-surface
            // split as an array for the same reason - and the order is DECLARED in the window
            // block below rather than left as something a reader has to know, because a bare
            // [4,1,2] whose meaning lives only in a comment is how a graph ends up mislabelled.
            std::vector<crow::json::wvalue> vOut;
            vOut.reserve(vSamples.size());
            for (const ActivitySample& smp : vSamples)
            {
                std::vector<crow::json::wvalue> vBy;
                vBy.reserve(kCountedSurfaces);
                for (size_t n = 0; n < kCountedSurfaces; ++n)
                    vBy.push_back(crow::json::wvalue(smp.mnRequests[n]));

                crow::json::wvalue e;
                e["t"]   = smp.mnSecond;
                e["req"] = std::move(vBy);
                e["err"] = smp.mnErrors;
                e["in"]  = smp.mnBytesIn;
                e["out"] = smp.mnBytesOut;
                vOut.push_back(std::move(e));
            }

            std::vector<crow::json::wvalue> vNames;
            for (size_t n = 0; n < kCountedSurfaces; ++n)
                vNames.push_back(crow::json::wvalue(SurfaceName(static_cast<eSurface>(n))));

            crow::json::wvalue window;
            window["surfaces"] = std::move(vNames);   // what each sample's "req" array is indexed by
            // Seconds and step as RETURNED, after clamping, not as requested. Each sample's "t" is
            // the first second of its bucket.
            window["seconds"]  = vSamples.size() * nStep;
            window["step"]     = nStep;
            window["capacity"] = ActivityMeter::kWindowSeconds;
            // The second the last sample belongs to is STILL ACCRUING. Said out loud so a client
            // can draw it as provisional instead of reporting every refresh as a sudden drop.
            window["now"]      = nNowUS / LOOMTIME::kMicrosPerSecond;

            crow::json::wvalue out;
            out["session"] = std::move(session);
            out["window"]  = std::move(window);
            out["samples"] = std::move(vOut);
            return Ok(out.dump());
        });

        //------------------------------------------------------------------------------------
        // Triage run history - what Watcher's background agent invocations have actually cost.
        // See persist/RunLedger.h. Read-only: runs are recorded internally by Watcher, never
        // posted here - there is no client this needs to accept a run report FROM.
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/triage/runs").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            std::vector<TriageRun> vRuns;
            if (mpLedger)
                vRuns = mpLedger->Recent(ParamSize(req, "limit", 50));

            std::vector<crow::json::wvalue> vOut;
            for (const TriageRun& r : vRuns)
            {
                crow::json::wvalue e;
                e["at"]           = r.mnAtUS;
                e["duration_ms"]  = r.mnDurationMS;
                e["cost_usd"]     = r.mfCostUSD;
                e["input_tokens"] = r.mnInputTokens;
                e["output_tokens"] = r.mnOutputTokens;
                e["jots_given"]   = r.mnJotsGiven;
                e["success"]      = r.mbSuccess;
                e["trigger"]      = r.msTrigger;
                if (!r.msSessionID.empty()) e["session_id"] = r.msSessionID;
                if (!r.msFailure.empty())   e["failure"]    = r.msFailure;
                vOut.push_back(std::move(e));
            }

            crow::json::wvalue out;
            out["runs"] = std::move(vOut);
            return Ok(out.dump());
        });

        //------------------------------------------------------------------------------------
        // Access list
        //
        // The list is edited over the network by the thing the list controls, which is what makes
        // this different from every other route here: a mistake is not a bad response, it is a
        // service that has stopped answering. Two guards, at different strengths:
        //
        //   IpAcl always allows loopback           - a floor, not overridable, so somebody at the
        //                                            machine can always repair a bad list.
        //   PUT refuses to lock the caller out     - advice, overridable with ?force=1, because
        //                                            "allow the LAN but not this laptop" is a
        //                                            legitimate thing to want to configure from
        //                                            the laptop you are about to stop using.
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/acl").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            bool bEnabled = false;
            std::vector<AclEntry> vEntries;
            mAcl.Get(bEnabled, vEntries);

            crow::json::wvalue out;
            out["enabled"] = bEnabled;
            // Echoing the caller's address back is what lets the dashboard offer "add this machine"
            // without the operator having to know what address they arrive from - which, behind any
            // kind of NAT or a dual-stack listener, they routinely do not.
            out["caller"]  = req.remote_ip_address;
            out["caller_is_loopback"] = IpAcl::IsLoopback(req.remote_ip_address);

            std::vector<crow::json::wvalue> vOut;
            for (const AclEntry& e : vEntries)
            {
                crow::json::wvalue entry;
                entry["rule"] = e.msRule;
                entry["note"] = e.msNote;
                vOut.push_back(std::move(entry));
            }
            out["entries"] = std::move(vOut);
            return Ok(out.dump());
        });

        CROW_ROUTE(mApp, "/acl").methods(crow::HTTPMethod::Put)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            const std::string sBad = UnknownParam(req, { "force" });
            if (!sBad.empty())
                return Fail(400, "unknown query parameter '" + sBad + "'");

            auto body = crow::json::load(req.body);
            if (!body || !body.has("enabled"))
                return Fail(400, "expected {\"enabled\":bool,\"entries\":[{\"rule\",\"note\"}]}");

            const bool bEnabled = body["enabled"].b();

            std::vector<AclEntry> vEntries;
            if (body.has("entries"))
            {
                for (const auto& e : body["entries"])
                {
                    AclEntry entry;
                    if (e.t() == crow::json::type::String)
                    {
                        entry.msRule = e.s();
                    }
                    else
                    {
                        if (!e.has("rule"))
                            return Fail(400, "each entry needs a 'rule'");
                        entry.msRule = e["rule"].s();
                        if (e.has("note"))
                            entry.msNote = e["note"].s();
                    }
                    vEntries.push_back(entry);
                }
            }

            // Enabling with nothing listed would leave only loopback able to reach the service.
            // That is a coherent thing to ask for but almost never what somebody means, so it has
            // to be asked for explicitly.
            if (bEnabled && vEntries.empty() && !ParamFlag(req, "force"))
                return Fail(400, "enabling an empty list would leave only this machine able to "
                                 "reach Loom - pass ?force=1 if that is what you want");

            // The lockout check runs against the PROPOSED list, before anything is applied. Parse
            // failures are reported here too so the caller gets the offending rule rather than a
            // generic rejection out of Set().
            if (bEnabled && !ParamFlag(req, "force") && !IpAcl::IsLoopback(req.remote_ip_address))
            {
                uint8_t caller[16];
                if (!IpAcl::ParseAddress(req.remote_ip_address, caller))
                    return Fail(400, "cannot verify this change would not lock you out: your own "
                                     "address '" + req.remote_ip_address + "' is unparseable - "
                                     "pass ?force=1 to apply it anyway");

                bool bCovered = false;
                for (const AclEntry& e : vEntries)
                {
                    AclRule rule;
                    if (!IpAcl::ParseRule(e.msRule, rule))
                        return Fail(400, "'" + e.msRule + "' is not an address or CIDR range");
                    if (IpAcl::Matches(rule, caller))
                    {
                        bCovered = true;
                        break;
                    }
                }

                if (!bCovered)
                    return Fail(403, "this list does not include your own address " +
                                     req.remote_ip_address + ", so applying it would lock you out "
                                     "of this page - add it, or pass ?force=1 if you mean to");
            }

            std::string sBadRule;
            if (std::error_code ec = mAcl.Set(bEnabled, vEntries, sBadRule))
            {
                if (!sBadRule.empty())
                    return Fail(400, "'" + sBadRule + "' is not an address or CIDR range");
                return Fail(500, "could not write the access list: " + ec.message());
            }

            bool bNowEnabled = false;
            std::vector<AclEntry> vNow;
            mAcl.Get(bNowEnabled, vNow);
            return Ok("{\"enabled\":" + std::string(bNowEnabled ? "true" : "false") +
                      ",\"count\":" + std::to_string(vNow.size()) + "}");
        });

        //------------------------------------------------------------------------------------
        // Watched sources
        //
        // No background thread anywhere in here - GET /watch stats every configured path right
        // now, on the calling thread, which is what lets "has this changed" stay a cheap on-demand
        // question instead of a filesystem watcher with debounce logic. See persist/WatchList.h.
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/watch").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            std::vector<std::string> vPaths;
            mWatch.Get(vPaths);

            crow::json::wvalue out;
            out["paths"] = vPaths;

            std::vector<crow::json::wvalue> vFiles;
            for (const WatchStatus& s : mWatch.Resolve())
            {
                crow::json::wvalue f;
                f["path"]         = s.msPath;
                f["exists"]       = s.mbExists;
                f["size"]         = s.mnSizeBytes;
                f["mtimeUS"]      = s.mnMtimeUS;
                f["pending"]      = s.mbPending;
                f["lastIngestUS"] = s.mnLastIngestUS;
                vFiles.push_back(std::move(f));
            }
            out["files"] = std::move(vFiles);
            return Ok(out.dump());
        });

        CROW_ROUTE(mApp, "/watch").methods(crow::HTTPMethod::Put)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            auto body = crow::json::load(req.body);
            if (!body || !body.has("paths") || body["paths"].t() != crow::json::type::List)
                return Fail(400, "expected {\"paths\":[\"...\"]}");

            std::vector<std::string> vPaths;
            for (const auto& p : body["paths"])
            {
                if (p.t() != crow::json::type::String)
                    return Fail(400, "each entry in 'paths' must be a string");
                vPaths.push_back(p.s());
            }

            std::string sError;
            if (std::error_code ec = mWatch.Set(vPaths, sError))
                return Fail(500, sError.empty() ? ec.message() : sError);

            std::vector<std::string> vNow;
            mWatch.Get(vNow);
            return Ok("{\"count\":" + std::to_string(vNow.size()) + "}");
        });

        CROW_ROUTE(mApp, "/watch/ingest").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");

            auto body = crow::json::load(req.body);
            if (!body || !body.has("path") || body["path"].t() != crow::json::type::String)
                return Fail(400, "expected {\"path\":\"...\"}");
            const std::string sPath = body["path"].s();

            // Only a path already on the watch list can be ingested here - this route is a
            // trigger for a configured source, not a general "read any file on this machine"
            // endpoint.
            std::vector<std::string> vConfigured;
            mWatch.Get(vConfigured);
            bool bWatched = false;
            for (const std::string& s : vConfigured)
            {
                if (s == sPath) { bWatched = true; break; }
            }
            if (!bWatched)
                return Fail(400, "'" + sPath + "' is not on the watch list");

            ImportStats st;
            if (std::error_code ec = IMPORT::JotsLog(sPath, mStore, "user", st))
                return Fail(400, "import failed: " + ec.message());

            // Reuse Resolve()'s stat rather than re-implementing it here - whatever it reports as
            // current right now is exactly what "ingested as of" should record.
            for (const WatchStatus& s : mWatch.Resolve())
            {
                if (s.msPath == sPath && s.mbExists)
                {
                    mWatch.MarkIngested(sPath, s.mnSizeBytes, s.mnMtimeUS);
                    break;
                }
            }

            crow::json::wvalue out;
            out["lines"]     = st.mnLines;
            out["imported"]  = st.mnImported;
            out["skipped"]   = st.mnSkipped;
            out["malformed"] = st.mnMalformed;
            out["bumped"]    = st.mnBumped;
            if (st.mnImported)
            {
                out["oldestUS"] = st.mnOldestUS;
                out["newestUS"] = st.mnNewestUS;
            }
            return Ok(out.dump());
        });

        //------------------------------------------------------------------------------------
        // History, restore and purge
        //------------------------------------------------------------------------------------

        CROW_ROUTE(mApp, "/history").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            if (!mpHistory)       return Fail(403, "running without persistence - no history log");

            const std::string sBad = UnknownParam(req, { "limit", "offset", "id", "from", "to" });
            if (!sBad.empty())
                return Fail(400, "unknown query parameter '" + sBad + "'");

            const tJotID idFilter = ParamI64(req, "id", kInvalidJotID);

            std::vector<HistoryEntry> vEntries;
            size_t nTotal = 0;
            if (req.url_params.get("from") || req.url_params.get("to"))
            {
                // A time range - one calendar day, typically - read from whichever files hold it, so
                // it reaches back past the in-memory window. Every row in the range; no paging.
                if (idFilter != kInvalidJotID)
                    return Fail(400, "'id' cannot be combined with 'from'/'to'");
                mpHistory->ListRange(ParamI64(req, "from", 0), ParamI64(req, "to", INT64_MAX), vEntries);
                nTotal = vEntries.size();
            }
            else
            {
                mpHistory->List(idFilter, ParamSize(req, "limit", 60), ParamSize(req, "offset", 0),
                                vEntries, nTotal);
            }

            std::vector<crow::json::wvalue> vOut;
            for (const HistoryEntry& e : vEntries)
            {
                crow::json::wvalue entry;
                entry["seq"]     = e.mnSeq;
                entry["at"]      = e.mnAtUS;
                entry["op"]      = e.mbDelete ? "del" : "put";
                entry["id"]      = e.mID;
                entry["name"]    = e.msName;
                entry["editor"]  = e.msEditor;
                // The declared identity and the observed address, side by side. Omitted when there
                // is none rather than sent as an empty string, so the page can tell "we did not
                // record one" from "it came from nowhere".
                if (!e.msOrigin.empty())
                    entry["origin"] = e.msOrigin;
                // Set when this row was part of one act that touched several jots - a tag merge.
                // The page groups rows by it and offers to undo the whole operation.
                if (e.mnTxnID != 0)
                    entry["txn"] = e.mnTxnID;
                entry["summary"] = e.msSummary;
                // How many logged mutations this row stands for; 1 unless a run of edits to one jot
                // was folded into it. The seq is the run's newest, which is what a restore targets.
                entry["edits"]   = e.mnCoalesced;
                vOut.push_back(std::move(entry));
            }

            const HistoryStats st = mpHistory->Stats();
            crow::json::wvalue out;
            out["entries"]  = std::move(vOut);
            out["total"]    = nTotal;
            out["recorded"] = st.mnEntries;
            out["bytes"]    = st.mnBytes;
            out["segments"] = st.mnSegments;
            out["sealed_bytes"] = st.mnSealedBytes;
            return Ok(out.dump());
        });

        // What the whole log adds up to: all-time totals, and the hours in [from, to] that had any
        // activity, each split into a person's writes and an agent's. Hours rather than days because
        // a day is the VIEWER'S day - the page buckets them into its own calendar, DST and all.
        // Compact on purpose: a year of busy hours is thousands of rows.
        //
        //   totals: { added: [human, agent], updated: [...], deleted, todo_added, todo_done, triaged }
        //   hours:  [[hour, human x6, agent x6], ...]   hour = whole hours since the epoch, UTC,
        //                                              kinds in the order totals lists them
        CROW_ROUTE(mApp, "/history/activity").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            if (!mpHistory)       return Fail(403, "running without persistence - no history log");

            const std::string sBad = UnknownParam(req, { "from", "to" });
            if (!sBad.empty())
                return Fail(400, "unknown query parameter '" + sBad + "'");

            ActivitySummary sum;
            mpHistory->Activity(ParamI64(req, "from", 0), ParamI64(req, "to", INT64_MAX), sum);

            static const char* const kNames[kActKinds] =
                { "added", "updated", "deleted", "todo_added", "todo_done", "triaged" };

            crow::json::wvalue totals;
            for (int k = 0; k < kActKinds; ++k)
            {
                totals[kNames[k]][0] = sum.mTotals[0][k];
                totals[kNames[k]][1] = sum.mTotals[1][k];
            }

            std::vector<crow::json::wvalue> vHours;
            vHours.reserve(sum.mHours.size());
            for (const ActivityHour& h : sum.mHours)
            {
                crow::json::wvalue row;
                row[0] = h.mnHour;
                for (int nWho = 0; nWho < 2; ++nWho)
                    for (int k = 0; k < kActKinds; ++k)
                        row[1 + nWho * kActKinds + k] = h.mCounts[nWho][k];
                vHours.push_back(std::move(row));
            }

            crow::json::wvalue out;
            out["first_at"] = sum.mnFirstAtUS;
            out["totals"]   = std::move(totals);
            out["hours"]    = std::move(vHours);
            return Ok(out.dump());
        });

        // Re-applies one logged version. A `put` entry restores itself; a `del` entry restores what
        // was in force immediately before it, because "undo this delete" is the only thing anybody
        // means by restoring a deletion.
        CROW_ROUTE(mApp, "/history/restore").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            if (!mpHistory)       return Fail(403, "running without persistence - no history log");

            auto body = crow::json::load(req.body);
            if (!body || (!body.has("seq") && !body.has("txn")))
                return Fail(400, "expected {\"seq\":N} or {\"txn\":N}");

            // A TRANSACTION IS A DIFFERENT SHAPE OF REQUEST, not a variant of a seq, so it is
            // answered before anything reads a sequence number. `undo` chooses between putting the
            // affected jots back as that operation left them and putting them back as they were
            // before it - and for a tag merge, which is what transactions exist for, only the
            // second one means anything. See persist/Undo.h.
            if (body.has("txn"))
            {
                const uint64_t nTxnID = static_cast<uint64_t>(body["txn"].u());
                const bool bUndo = body.has("undo") && body["undo"].b();

                UndoReport report;
                std::string sUndoError;
                if (std::error_code ec = UNDO::ByTransaction(mOps, *mpHistory, nTxnID, bUndo,
                                                             req.remote_ip_address, report,
                                                             sUndoError))
                    return Fail(StatusFor(ec), sUndoError);

                std::vector<crow::json::wvalue> vItems;
                for (const UndoItem& item : report.mItems)
                {
                    crow::json::wvalue j;
                    j["id"]   = item.mID;
                    j["name"] = item.msName;
                    if (item.mnFromSeq != 0)
                        j["from_seq"] = item.mnFromSeq;
                    j["restored"]  = item.mbRestored;
                    j["no_change"] = item.mbNoChange;
                    if (!item.msError.empty())
                        j["error"] = item.msError;
                    vItems.push_back(std::move(j));
                }

                crow::json::wvalue out;
                out["txn"]       = nTxnID;
                out["undo"]      = bUndo;
                out["restored"]  = report.mnRestored;
                out["unchanged"] = report.mnUnchanged;
                out["failed"]    = report.mnFailed;
                out["jots"]      = std::move(vItems);
                return Ok(out.dump());
            }

            const uint64_t nSeq = static_cast<uint64_t>(body["seq"].i());
            // expect_updated is the multi-agent guard, same as PATCH: pass the value you last saw
            // and a concurrent edit comes back 409 instead of this restore silently clobbering it.
            const int64_t nExpectUpdatedUS = body.has("expect_updated") ? body["expect_updated"].i() : 0;

            HistoryEntry entry;
            if (!mpHistory->Get(nSeq, entry))
                return Fail(404, "no history entry " + std::to_string(nSeq) +
                                 " - it may have aged out of the log");

            HistoryEntry target = entry;
            if (entry.mbDelete && !mpHistory->Previous(nSeq, target))
                return Fail(404, "nothing to restore: this jot was deleted with no earlier version "
                                 "still in the log");

            FlatJot record;
            std::string sError;
            if (target.msRecord.empty() || !JOTJSON::ParseFlat(target.msRecord, record, sError))
                return Fail(500, "history entry is unreadable: " + sError);

            // The record carries the origin of whoever wrote that old version; the restore is a new
            // write and it came from here, so it is stamped like any other - the same reasoning
            // Ops::Restore applies to `updated`.
            record.msOrigin = req.remote_ip_address;

            tJotID   conflictID = kInvalidJotID;
            AddResult result;
            if (std::error_code ec = mOps.Restore(record, nExpectUpdatedUS, conflictID, result))
            {
                if (conflictID != kInvalidJotID)
                    return Fail(409, "the name '" + record.msName + "' now belongs to jot " +
                                     std::to_string(conflictID) + " - rename or remove that one "
                                     "first, or this restore would leave two jots claiming it");
                return Fail(ec);
            }

            crow::json::wvalue out;
            out["restored"]      = true;
            out["from_seq"]      = target.mnSeq;
            out["undid_delete"]  = entry.mbDelete;
            // True when the jot was already on that version, so nothing was written. Without it the
            // only evidence is a history point that never appears, which reads as a dropped write.
            out["no_change"]     = result.mbNoChange;
            out["jot"]           = crow::json::load(
                JOTJSON::ToJson(Flatten(result.mJot, Names()), false));
            return Ok(out.dump());
        });

        // Writes the request file and hands back the instructions. NOTHING IS ERASED HERE - see
        // persist/Purge.h for why the destructive half cannot run inside a live server.
        CROW_ROUTE(mApp, "/purge/request").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            if (!mpJournal)       return Fail(403, "running without persistence - nothing to purge");

            auto body = crow::json::load(req.body);
            if (!body || !body.has("ids"))
                return Fail(400, "expected {\"ids\":[...],\"reason\":\"...\"}");

            PurgeRequest request;
            request.mnCreatedUS   = LOOMTIME::NowMicros();
            request.msRequestedBy = req.remote_ip_address;
            if (body.has("reason"))
                request.msReason = body["reason"].s();

            for (const auto& id : body["ids"])
                request.mIDs.push_back(static_cast<tJotID>(id.i()));

            if (request.mIDs.empty())
                return Fail(400, "name at least one jot id to purge");

            // Labels are captured NOW, while the jots still exist, because the confirmation step
            // happens after the service is stopped and there is nothing left to look them up in.
            for (tJotID id : request.mIDs)
            {
                PurgeLabel label;
                label.mID = id;
                Jot jot;
                if (!mOps.Get(id, jot))
                {
                    const FlatJot flat = Flatten(jot, Names());
                    label.msName = flat.msName;
                    const std::string& sSrc = flat.msSummary.empty() ? flat.msText : flat.msSummary;
                    label.msSummary = sSrc.substr(0, 100);
                    if (sSrc.size() > 100)
                        label.msSummary += "...";
                }
                request.mLabels.push_back(label);
            }

            const std::string sPath = PURGE::RequestPath(DataDir());
            if (std::error_code ec = PURGE::WriteRequest(sPath, request))
                return Fail(500, "could not write the purge request: " + ec.message());

            crow::json::wvalue out;
            out["written"]      = sPath;
            out["ids"]          = request.mIDs.size();
            out["instructions"] = PURGE::AgentInstructions(DataDir(), request);
            return Ok(out.dump());
        });

        CROW_ROUTE(mApp, "/purge/request").methods(crow::HTTPMethod::Get)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            if (!mpJournal)       return Fail(403, "running without persistence");

            const std::string sPath = PURGE::RequestPath(DataDir());
            PurgeRequest request;
            std::string sError;
            if (!PURGE::ReadRequest(sPath, request, sError))
                return Fail(404, sError);

            std::vector<crow::json::wvalue> vJots;
            for (const PurgeLabel& label : request.mLabels)
            {
                crow::json::wvalue entry;
                entry["id"]      = label.mID;
                entry["name"]    = label.msName;
                entry["summary"] = label.msSummary;
                vJots.push_back(std::move(entry));
            }

            crow::json::wvalue out;
            out["created"]      = request.mnCreatedUS;
            out["reason"]       = request.msReason;
            out["requested_by"] = request.msRequestedBy;
            out["jots"]         = std::move(vJots);
            out["instructions"] = PURGE::AgentInstructions(DataDir(), request);
            return Ok(out.dump());
        });

        // Cancelling is just removing the file, and it is the reason the request is inert until
        // somebody runs the offline half: right up to that point this undoes the whole thing.
        CROW_ROUTE(mApp, "/purge/request").methods(crow::HTTPMethod::Delete)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            if (!mpJournal)       return Fail(403, "running without persistence");

            PURGE::ClearRequest(PURGE::RequestPath(DataDir()));
            return Ok("{\"cancelled\":true}");
        });

        CROW_ROUTE(mApp, "/admin/snapshot").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            if (!mpJournal)       return Fail(403, "running without persistence");

            size_t nWritten = 0;
            if (std::error_code ec = SNAPSHOT::Write(mSnapConfig, mStore, mpJournal, nWritten))
                return Fail(ec);

            return Ok("{\"records\":" + std::to_string(nWritten) + "}");
        });

        // Forces everything queued to be written and fsynced. This is what a caller uses when it
        // needs to KNOW a write survived, without paying --sync=always on every request.
        CROW_ROUTE(mApp, "/admin/flush").methods(crow::HTTPMethod::Post)
        ([this](const crow::request& req)
        {
            if (!Authorized(req)) return Fail(401, "missing or invalid bearer token");
            if (!mpJournal)       return Fail(403, "running without persistence");

            if (std::error_code ec = mpJournal->Flush())
                return Fail(ec);

            return Ok("{\"flushed\":true}");
        });
    }
};


//====================================================================================================

HttpServer::HttpServer(Ops& ops, JotStore& store, const HttpConfig& config,
                       Journal* pJournal, const SnapshotConfig& snapConfig, IpAcl& acl,
                       History* pHistory, WatchList& watch, Watcher* pWatcher, RunLedger* pLedger,
                       JotStatus* pJotStatus, const TriageClient* pResolver)
    : mpImpl(std::make_unique<Impl>(ops, store, config, pJournal, snapConfig, acl, pHistory, watch,
                                    pWatcher, pLedger, pJotStatus, pResolver))
{
    mpImpl->Routes();
}

HttpServer::~HttpServer() = default;

const std::string& HttpServer::AdvertisedOrigin() const
{
    return mpImpl->msOrigin;
}

std::error_code HttpServer::Run()
{
    // Crow's own logging is chatty and formats nothing like the rest of the service; route it
    // through the same output path so there is one log, not two.
    crow::logger::setLogLevel(crow::LogLevel::Warning);

    const size_t nThreads = mpImpl->mConfig.mnThreads != 0
        ? mpImpl->mConfig.mnThreads
        : std::thread::hardware_concurrency();

    mpImpl->mApp
        .bindaddr(mpImpl->mConfig.msBind)
        .port(mpImpl->mConfig.mnPort)
        .concurrency(static_cast<std::uint16_t>(nThreads))
        .run();

    // Crow reports a failed bind by logging it and returning from run() as if it had served and
    // stopped. Left at that, the process exits 0 and systemd's Restart=on-failure never fires -
    // which is exactly what happens when the interface address is not up yet at boot. is_bound()
    // is only set once the bind succeeded, so its absence here means we never served at all. Crow
    // has already logged the precise errno just above; this code exists to make the exit non-zero.
    if (!mpImpl->mApp.is_bound())
        return std::make_error_code(std::errc::not_connected);

    return LoomOK();
}

void HttpServer::Stop()
{
    if (mpImpl && !mpImpl->mbStopping.exchange(true))
        mpImpl->mApp.stop();
}
