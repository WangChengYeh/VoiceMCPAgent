import test from "node:test";
import assert from "node:assert/strict";
import {createVoiceMCPAgent} from "./voice-mcp.mjs";

test("JS bridge sends only a named native credential profile", async()=>{
  const messages=[];
  const api=createVoiceMCPAgent(()=>({postMessage:async m=>{
    messages.push(m);return {phase:m.action==="stop"?"stopping":"starting"};
  }}));
  assert.equal((await api.start("approved-profile")).phase,"starting");
  await api.status();await api.stop();
  assert.deepEqual(messages,[{action:"start",credentialProfile:"approved-profile"},{action:"status"},{action:"stop"}]);
  await assert.rejects(()=>api.start({runtimeKey:"must-not-cross-js"}),/credential_profile_required/);
  assert.equal(messages.length,3);
  await assert.rejects(()=>createVoiceMCPAgent(()=>undefined).status(),/native_bridge_unavailable/);
});
