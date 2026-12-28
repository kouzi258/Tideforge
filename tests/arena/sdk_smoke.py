"""Optional integration check. Only this test requires the official mcp package."""
import asyncio
import json
from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client
from test_engine import EXE


async def main():
    server = StdioServerParameters(command=str(EXE))
    async with stdio_client(server) as (read, write):
        async with ClientSession(read, write) as session:
            info=await session.initialize()
            tools=await session.list_tools()
            resources=await session.list_resources()
            assert info.capabilities.tools is not None
            assert len(tools.tools)>=9 and len(resources.resources)>=7
            for resource in resources.resources:
                value=await session.read_resource(resource.uri)
                assert value.contents
                if resource.mimeType=="application/json":
                    json.loads(value.contents[0].text)
            async def call(key,**args):
                reply=await session.call_tool("arena_"+key,args)
                assert not reply.isError, reply
                assert json.loads(reply.content[0].text)==reply.structuredContent
                return reply.structuredContent
            await call("help")
            assert [b["id"] for b in (await call("baselines"))["baselines"]]==["practice","standard","hard","impossible","impossible_full","impossible_attack"]
            start=await call("new",opponent="hard",faction="gale")
            core=next(v["id"] for v in start["own"] if v["kind"]=="MCV")
            m=start["match"]
            s=await call("step",match=m,tick=0,actions=[{"cmd":"use","actor":core}],ticks=95)
            assert any(v["kind"]=="Base" for v in s["own"])
            assert (await call("sites",match=m,kind="Refinery"))["sites"]
            assert (await call("terrain",match=m))["terrain"]
            assert (await call("rules",section="unit",kind="Tank"))["unit"]["cost"]>0
            assert (await call("observe",match=m))["tick"]==95
            assert (await call("status"))["match"]==m
            await call("close",match=m)
            print(info.protocolVersion,info.serverInfo.name,len(tools.tools),"tools",len(resources.resources),"resources OK")


if __name__ == "__main__":
    asyncio.run(main())
