const path = require("path");
const { spawnSync } = require("child_process");

const enginePath = path.join(
  __dirname,
  process.platform === "win32" ? "engine.exe" : "engine"
);

function jsonResponse(statusCode, body) {
  return {
    statusCode,
    headers: { "Content-Type": "application/json; charset=utf-8" },
    body: JSON.stringify(body)
  };
}

exports.handler = async (event) => {
  if (event.httpMethod !== "POST") {
    return jsonResponse(405, { ok: false, error: "Method Not Allowed" });
  }

  let request;
  try {
    const body = event.isBase64Encoded
      ? Buffer.from(event.body || "", "base64").toString("utf8")
      : event.body || "";
    request = JSON.parse(body);
  } catch (_error) {
    return jsonResponse(400, { ok: false, error: "Request body must be valid JSON." });
  }

  if (!request || typeof request.expression !== "string") {
    return jsonResponse(400, { ok: false, error: "Expression must be a string." });
  }

  if (Buffer.byteLength(request.expression, "utf8") >= 1024) {
    return jsonResponse(400, { ok: false, error: "Expression is too long." });
  }

  const result = spawnSync(enginePath, ["--json", request.expression], {
    encoding: "utf8",
    timeout: 10000,
    maxBuffer: 10 * 1024 * 1024
  });

  if (result.error) {
    console.error("Could not run C expression engine:", result.error);
    return jsonResponse(500, { ok: false, error: "C expression engine failed to start." });
  }

  if (result.status !== 0) {
    console.error("C expression engine exited unsuccessfully:", result.stderr);
    return jsonResponse(500, { ok: false, error: "C expression engine failed." });
  }

  try {
    JSON.parse(result.stdout);
  } catch (error) {
    console.error("C expression engine returned invalid JSON:", error);
    return jsonResponse(500, { ok: false, error: "C expression engine returned an invalid response." });
  }

  return {
    statusCode: 200,
    headers: { "Content-Type": "application/json; charset=utf-8" },
    body: result.stdout.trim()
  };
};
