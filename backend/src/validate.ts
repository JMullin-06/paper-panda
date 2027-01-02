// Checks every request passes before a handler sees it.
import { ApiError } from './http';

/** 60 KiB, so that a save sent with fetch's keepalive still fits. */
export const MAX_BODY_BYTES = 60 * 1024;

export type JsonObject = Record<string, unknown>;

// SameSite cookies are the first defence against another site sending requests as the player.
// These are the next two. A missing ALLOWED_ORIGIN refuses every write.
export function checkWriteRequest(request: Request, allowedOrigin: string | undefined): void {
  if (!allowedOrigin || request.headers.get('Origin') !== allowedOrigin ||
      request.headers.get('X-PP-Request') !== '1') {
    throw new ApiError('forbidden');
  }
  const type = request.headers.get('Content-Type')?.split(';')[0].trim().toLowerCase();
  if (type !== 'application/json') throw new ApiError('unsupported_type');
}

// The declared length can be missing or wrong, so the bytes are counted as they arrive.
async function readLimited(request: Request): Promise<Uint8Array> {
  if (Number(request.headers.get('Content-Length')) > MAX_BODY_BYTES) throw new ApiError('too_large');
  const chunks: Uint8Array[] = [];
  let size = 0;
  if (request.body) {
    const reader = (request.body as ReadableStream<Uint8Array>).getReader();
    for (;;) {
      const { done, value } = await reader.read();
      if (done) break;
      size += value.byteLength;
      if (size > MAX_BODY_BYTES) {
        await reader.cancel();
        throw new ApiError('too_large');
      }
      chunks.push(value);
    }
  }
  const bytes = new Uint8Array(size);
  let at = 0;
  for (const chunk of chunks) {
    bytes.set(chunk, at);
    at += chunk.byteLength;
  }
  return bytes;
}

/** The body as a JSON object. Endpoints then check the fields they accept with onlyFields(). */
export async function readJsonObject(request: Request): Promise<JsonObject> {
  const bytes = await readLimited(request);
  let value: unknown;
  try {
    value = JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(bytes));
  } catch {
    throw new ApiError('invalid_request');
  }
  if (typeof value !== 'object' || value === null || Array.isArray(value)) {
    throw new ApiError('invalid_request');
  }
  return value as JsonObject;
}

/** Unknown fields are refused, not ignored: a client can't slip in an account ID. */
export function onlyFields(body: JsonObject, allowed: readonly string[]): void {
  if (Object.keys(body).some((key) => !allowed.includes(key))) throw new ApiError('invalid_request');
}
