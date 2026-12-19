import assert from 'node:assert/strict';
import { randomUUID } from 'node:crypto';
import { afterEach, beforeEach, describe, it } from 'node:test';
import { jwtVerify } from 'jose';
import { AUTH_ERROR } from '../auth/auth.models.ts';
import type { ServerConfig } from '../config/config.models.ts';
import { createContainer } from '../container.ts';
import { FakeMailer } from '../dev/fake-mailer.ts';
import type { MessageView } from '../messages/messages.models.ts';
import { FakeAccountRepository, FakeCodeRepository, FakeMessageRepository, FakePushSender, testConfig } from '../testing/fakes.ts';
import { TYPES } from '../types.ts';
import type { ApiServer } from './api-server.ts';
import { HTTP_STATUS } from './http.models.ts';

const CONFIG = testConfig();
const ALICE = 'alice@example.com';
const PASSWORD = 'correct horse battery';

describe('ApiServer', () => {
  let mailer: FakeMailer;
  let pushes: FakePushSender;
  let server: ApiServer;
  let baseUrl: string;

  const startServer = async (overrides: Partial<ServerConfig> = {}): Promise<void> => {
    const container = createContainer({ ...CONFIG, mailer: { ...CONFIG.mailer, url: await mailer.start(0) }, ...overrides });
    const accounts = new FakeAccountRepository();
    container.rebind(TYPES.AccountRepository).toConstantValue(accounts);
    container.rebind(TYPES.SessionRepository).toConstantValue(accounts);
    container.rebind(TYPES.CodeRepository).toConstantValue(new FakeCodeRepository());
    container.rebind(TYPES.MessageRepository).toConstantValue(new FakeMessageRepository());
    pushes = new FakePushSender();
    container.rebind(TYPES.PushSender).toConstantValue(pushes);
    server = container.get<ApiServer>(TYPES.ApiServer);
    baseUrl = `http://127.0.0.1:${await server.start()}`;
  };

  const restartServer = async (overrides: Partial<ServerConfig>): Promise<void> => {
    await server.stop();
    await mailer.stop();
    await startServer(overrides);
  };

  beforeEach(async () => {
    mailer = new FakeMailer(CONFIG.mailer.password);
    await startServer();
  });

  afterEach(async () => {
    await mailer.stop(); // first: it also exists when starting the server failed
    await server.stop();
  });

  const request = (path: string, token?: string, body?: unknown): Promise<Response> =>
    fetch(`${baseUrl}${path}`, {
      method: body === undefined ? 'GET' : 'POST',
      headers: {
        ...(token === undefined ? {} : { Authorization: `Bearer ${token}` }),
        ...(body === undefined ? {} : { 'Content-Type': 'application/json' }),
      },
      ...(body === undefined ? {} : { body: JSON.stringify(body) }),
      redirect: 'manual',
    });

  const post = (path: string, body: Record<string, unknown>, deviceName = 'PC'): Promise<Response> =>
    request(path, undefined, { deviceId: randomUUID(), deviceName, ...body });

  /** The code in the newest mail to this address. */
  const mailedCode = (email: string): string =>
    /\d{8}/.exec(mailer.mails.find(({ to }) => to === email)?.body ?? '')?.[0] ?? assert.fail(`no code for ${email}`);

  const tokenOf = async (response: Response): Promise<string> => {
    assert.equal(response.status, HTTP_STATUS.Ok);
    return ((await response.json()) as { token: string }).token;
  };

  const register = async (email = ALICE, password = PASSWORD): Promise<string> => {
    await post('/auth/register', { email, password });
    return tokenOf(await post('/auth/verify', { email, password, code: mailedCode(email) }));
  };

  const login = async (email: string, password: string, deviceName = 'PC'): Promise<Response> =>
    post('/auth/login', { email, password }, deviceName);

  const send = async (token: string, text: string, clientId: string = randomUUID()): Promise<Response> =>
    request('/api/messages', token, { clientId, text });

  const history = async (token: string, query = ''): Promise<MessageView[]> =>
    ((await (await request(`/api/messages${query}`, token)).json()) as { messages: MessageView[] }).messages;

  describe('accounts', () => {
    it('lets a registered address in after its code', async () => {
      const token = await register();
      assert.equal((await request('/api/messages', token)).status, HTTP_STATUS.Ok);
      await tokenOf(await login('Alice@Example.com ', PASSWORD));
    });

    it('does not let an unconfirmed address in, and sends it a code', async () => {
      await post('/auth/register', { email: ALICE, password: PASSWORD });
      const response = await login(ALICE, PASSWORD);
      assert.equal(response.status, HTTP_STATUS.Forbidden);
      assert.equal(((await response.json()) as { code: string }).code, AUTH_ERROR.EmailNotVerified);
      await tokenOf(await post('/auth/verify', { email: ALICE, password: PASSWORD, code: mailedCode(ALICE) }));
    });

    it('answers the same to a wrong password and an unknown address', async () => {
      await register();
      const answers = [await login(ALICE, 'wrong password'), await login('bob@example.com', PASSWORD)];
      assert.deepEqual(answers.map(({ status }) => status), [HTTP_STATUS.Unauthorized, HTTP_STATUS.Unauthorized]);
      assert.equal(await answers[0]?.text(), await answers[1]?.text());
    });

    it('refuses an address that is not on the list', async () => {
      const response = await post('/auth/register', { email: 'mallory@example.com', password: PASSWORD });
      assert.equal(response.status, HTTP_STATUS.Forbidden);
      assert.equal(mailer.mails.length, 0);
    });

    it('refuses a short password', async () => {
      assert.equal((await post('/auth/register', { email: ALICE, password: 'short' })).status, HTTP_STATUS.BadRequest);
    });

    it('does not confirm an account registered with another password', async () => {
      await post('/auth/register', { email: ALICE, password: PASSWORD });
      await post('/auth/register', { email: ALICE, password: 'password of an attacker' });
      const response = await post('/auth/verify', { email: ALICE, password: PASSWORD, code: mailedCode(ALICE) });
      assert.equal(response.status, HTTP_STATUS.BadRequest);
    });

    it('does not change a confirmed account by registering again', async () => {
      await register();
      const response = await post('/auth/register', { email: ALICE, password: 'password of an attacker' });
      assert.equal(response.status, HTTP_STATUS.Accepted);
      assert.equal((await login(ALICE, 'password of an attacker')).status, HTTP_STATUS.Unauthorized);
      await tokenOf(await login(ALICE, PASSWORD));
    });

    it('stops accepting a code after five wrong ones', async () => {
      await post('/auth/register', { email: ALICE, password: PASSWORD });
      const code = mailedCode(ALICE);
      const wrong = code === '00000000' ? '11111111' : '00000000';
      for (let i = 0; i < 5; i += 1) await post('/auth/verify', { email: ALICE, password: PASSWORD, code: wrong });
      const response = await post('/auth/verify', { email: ALICE, password: PASSWORD, code });
      assert.equal(response.status, HTTP_STATUS.BadRequest);
    });

    it('does not accept an expired code', async () => {
      await restartServer({ codeTtlMs: 0 });
      await post('/auth/register', { email: ALICE, password: PASSWORD });
      const response = await post('/auth/verify', { email: ALICE, password: PASSWORD, code: mailedCode(ALICE) });
      assert.equal(response.status, HTTP_STATUS.BadRequest);
    });

    it('sends one mail when asked repeatedly', async () => {
      await restartServer({ codeCooldownMs: 60_000 });
      for (let i = 0; i < 3; i += 1) await post('/auth/register', { email: ALICE, password: PASSWORD });
      assert.equal(mailer.mails.length, 1);
    });

    it('reports that the mail could not be sent', async () => {
      await restartServer({ mailer: { ...CONFIG.mailer, password: 'wrong', url: 'http://127.0.0.1:1' } });
      const response = await post('/auth/register', { email: ALICE, password: PASSWORD });
      assert.equal(response.status, HTTP_STATUS.Unavailable);
    });

    it('resets a forgotten password and signs the other devices out', async () => {
      const oldToken = await register();
      await post('/auth/password-reset/request', { email: ALICE });
      const code = mailedCode(ALICE);
      const newToken = await tokenOf(await post('/auth/password-reset', { email: ALICE, code, password: 'a new password' }));
      assert.equal((await request('/api/messages', newToken)).status, HTTP_STATUS.Ok);
      assert.equal((await request('/api/messages', oldToken)).status, HTTP_STATUS.Unauthorized);
      assert.equal((await login(ALICE, PASSWORD)).status, HTTP_STATUS.Unauthorized);
      const again = await post('/auth/password-reset', { email: ALICE, code, password: 'yet another one' });
      assert.equal(again.status, HTTP_STATUS.BadRequest);
    });

    it('does not tell that an address has no account', async () => {
      assert.equal((await post('/auth/password-reset/request', { email: ALICE })).status, HTTP_STATUS.Accepted);
      assert.equal(mailer.mails.length, 0);
    });

    it('slows down guessing', async () => {
      await restartServer({ authRateLimit: 2 });
      const statuses = [];
      for (let i = 0; i < 3; i += 1) statuses.push((await login(ALICE, PASSWORD)).status);
      assert.equal(statuses[2], HTTP_STATUS.TooManyRequests);
    });

    it('ends the session on logout', async () => {
      const token = await register();
      await request('/auth/logout', token, {});
      assert.equal((await request('/api/messages', token)).status, HTTP_STATUS.Unauthorized);
    });
  });

  it('lets the mobile app call it, but no other web page', async () => {
    const preflight = (origin: string): Promise<Response> =>
      fetch(`${baseUrl}/api/messages`, {
        method: 'OPTIONS',
        headers: { Origin: origin, 'Access-Control-Request-Method': 'POST', 'Access-Control-Request-Headers': 'authorization' },
      });
    const app = await preflight('https://localhost');
    const other = await preflight('https://evil.example');
    assert.equal(app.headers.get('access-control-allow-origin'), 'https://localhost');
    assert.equal(app.headers.get('access-control-allow-headers'), 'authorization');
    assert.equal(other.headers.get('access-control-allow-origin'), null);
  });

  it('refuses every API address without a session', async () => {
    const statuses = await Promise.all([
      request('/api/messages'),
      request('/api/messages', 'wrong', { clientId: randomUUID(), text: 'x' }),
      request('/api/upload-token', undefined, {}),
      request('/api/events?after=0'),
    ]);
    assert.deepEqual(
      statuses.map(({ status }) => status),
      Array(4).fill(HTTP_STATUS.Unauthorized),
    );
  });

  it('issues upload tokens upload-api accepts', async () => {
    const grant = (await (await request('/api/upload-token', await register(), {})).json()) as Record<string, string>;
    const { payload } = await jwtVerify(grant['token'] ?? '', new TextEncoder().encode(CONFIG.uploadApi.jwtSecret));
    assert.equal(payload['clientId'], CONFIG.uploadApi.clientId);
    assert.equal(payload['folder'], `sillybullet/${ALICE}`);
    assert.equal(grant['uploadUrl'], 'http://files.test/upload');
  });

  describe('messages', () => {
    it('saves a retried message once', async () => {
      const token = await register();
      const clientId = randomUUID();
      const first = await send(token, 'hello', clientId);
      const second = await send(token, 'hello', clientId);
      assert.deepEqual([first.status, second.status], [HTTP_STATUS.Created, HTTP_STATUS.Ok]);
      assert.equal((await history(token)).length, 1);
    });

    it('pages back through the history', async () => {
      const token = await register();
      for (const text of ['1', '2', '3', '4']) await send(token, text);
      const newest = await history(token, '?limit=2');
      const older = await history(token, `?limit=2&before=${newest[0]?.id}`);
      assert.deepEqual([...older, ...newest].map(({ text }) => text), ['1', '2', '3', '4']);
    });

    it('finds messages by text and by file name, page by page', async () => {
      const token = await register();
      for (const text of ['Buy MILK', 'nothing', 'milk again']) await send(token, text);
      const attachment = { name: 'milk.png', mime: 'image/png', size: 1, sha256: 'a'.repeat(64), parts: [{ fileId: 'x', size: 1 }] };
      await request('/api/messages', token, { clientId: randomUUID(), attachment });
      const newest = await history(token, '?search=milk&limit=2');
      const older = await history(token, `?search=milk&limit=2&before=${newest[0]?.id}`);
      assert.deepEqual(newest.map((message) => message.attachment?.name ?? message.text), ['milk again', 'milk.png']);
      assert.deepEqual(older.map(({ text }) => text), ['Buy MILK']);
    });

    it('lists only photos and films for the gallery', async () => {
      const token = await register();
      await send(token, 'text');
      for (const [name, mime] of [['a.png', 'image/png'], ['b.pdf', 'application/pdf'], ['c.mp4', 'video/mp4']]) {
        const attachment = { name, mime, size: 1, sha256: 'a'.repeat(64), parts: [{ fileId: 'x', size: 1 }] };
        await request('/api/messages', token, { clientId: randomUUID(), attachment });
      }
      const media = await history(token, '?kind=media');
      assert.deepEqual(media.map(({ attachment }) => attachment?.name), ['a.png', 'c.mp4']);
    });

    it('keeps the messages of other users apart', async () => {
      await send(await register('alice@example.com'), 'secret');
      assert.deepEqual(await history(await register('bob@example.com')), []);
    });

    it('adds download addresses to the parts of a file', async () => {
      const attachment = {
        name: 'film.mp4',
        mime: 'video/mp4',
        size: 3,
        sha256: 'a'.repeat(64),
        parts: [
          { fileId: 'one.bin', size: 2 },
          { fileId: 'sillybullet/alice+x@example.com/two.bin', size: 1 },
        ],
      };
      const token = await register();
      await request('/api/messages', token, { clientId: randomUUID(), attachment });
      const [message] = await history(token);
      assert.deepEqual(
        message?.attachment?.parts.map(({ url }) => url),
        ['http://files.test/file/one.bin', 'http://files.test/file/sillybullet%2Falice%2Bx%40example.com%2Ftwo.bin'],
      );
    });

    const invalid: Record<string, unknown> = {
      'an empty message': { clientId: randomUUID(), text: '  ' },
      'parts that do not add up': {
        clientId: randomUUID(),
        attachment: { name: 'a', mime: 'b', size: 5, sha256: 'a'.repeat(64), parts: [{ fileId: 'x', size: 4 }] },
      },
      'a file id that is a path': {
        clientId: randomUUID(),
        attachment: { name: 'a', mime: 'b', size: 4, sha256: 'a'.repeat(64), parts: [{ fileId: '../x', size: 4 }] },
      },
    };
    for (const [name, body] of Object.entries(invalid)) {
      it(`refuses ${name}`, async () => {
        assert.equal((await request('/api/messages', await register(), body)).status, HTTP_STATUS.BadRequest);
      });
    }
  });

  const change = (method: string, id: number, token: string, body?: unknown): Promise<Response> =>
    fetch(`${baseUrl}/api/messages/${id}`, {
      method,
      headers: { Authorization: `Bearer ${token}`, 'Content-Type': 'application/json' },
      ...(body === undefined ? {} : { body: JSON.stringify(body) }),
    });
  const idOf = async (response: Response): Promise<number> => ((await response.json()) as { message: MessageView }).message.id;

  describe('changes', () => {
    it('edits and deletes a message', async () => {
      const token = await register();
      const kept = await idOf(await send(token, 'tpyo'));
      const deleted = await idOf(await send(token, 'secret'));
      assert.equal((await change('PATCH', kept, token, { text: 'typo' })).status, HTTP_STATUS.Ok);
      assert.equal((await change('DELETE', deleted, token)).status, HTTP_STATUS.Ok);
      const messages = await history(token);
      assert.deepEqual(messages.map(({ text }) => text), ['typo']);
      assert.notEqual(messages[0]?.editedAt, null);
      assert.deepEqual(await history(token, '?search=secret'), []);
    });

    it('does not let one user change the messages of another', async () => {
      const id = await idOf(await send(await register(), 'mine'));
      const other = await register('bob@example.com');
      assert.equal((await change('PATCH', id, other, { text: 'x' })).status, HTTP_STATUS.NotFound);
      assert.equal((await change('DELETE', id, other)).status, HTTP_STATUS.NotFound);
    });

    it('refuses to empty a text message, and to change a deleted one', async () => {
      const token = await register();
      const id = await idOf(await send(token, 'text'));
      assert.equal((await change('PATCH', id, token, { text: '  ' })).status, HTTP_STATUS.NotFound);
      await change('DELETE', id, token);
      assert.equal((await change('PATCH', id, token, { text: 'x' })).status, HTTP_STATUS.NotFound);
      assert.equal((await change('DELETE', id, token)).status, HTTP_STATUS.NotFound);
    });

    it('does not bring a deleted message back when its sending is repeated', async () => {
      const token = await register();
      const clientId = randomUUID();
      await change('DELETE', await idOf(await send(token, 'x', clientId)), token);
      assert.equal((await send(token, 'x', clientId)).status, HTTP_STATUS.NotFound);
      assert.deepEqual(await history(token), []);
    });

    it('tells a device that was away what was edited and deleted', { timeout: 5000 }, async () => {
      const token = await register();
      const edited = await idOf(await send(token, 'before'));
      const deleted = await idOf(await send(token, 'gone'));
      const { revision } = (await (await request('/api/messages', token)).json()) as { revision: number };
      await change('PATCH', edited, token, { text: 'afterwards' });
      await change('DELETE', deleted, token);

      const stream = await request(`/api/events?since=${revision}`, token);
      const reader = (stream.body ?? assert.fail('no body')).pipeThrough(new TextDecoderStream()).getReader();
      let received = '';
      const readUntil = async (text: string): Promise<void> => {
        while (!received.includes(text)) received += (await reader.read()).value ?? assert.fail('stream ended');
      };
      await readUntil(`"id":${deleted},"revision"`);
      assert.match(received, /event: message\n[^]*"afterwards"[^]*event: deleted\n/);
      await send(token, 'live');
      await readUntil('"live"');
      await reader.cancel();
    });
  });

  describe('push', () => {
    const until = async (condition: () => boolean): Promise<void> => {
      while (!condition()) await new Promise((resolve) => setTimeout(resolve, 2));
    };

    it('notifies the other devices of the user only', { timeout: 5000 }, async () => {
      const computer = await register();
      const phone = await tokenOf(await login(ALICE, PASSWORD, 'Phone'));
      const stranger = await register('bob@example.com');
      await request('/api/push-token', phone, { token: 'phone' });
      await request('/api/push-token', stranger, { token: 'stranger' });
      await send(phone, 'from the phone itself');
      await send(computer, 'hello');
      await until(() => pushes.sent.length > 0);
      assert.deepEqual(pushes.sent, [{ token: 'phone', title: 'PC', body: 'hello' }]);
    });

    it('forgets a phone whose app is gone', { timeout: 5000 }, async () => {
      const computer = await register();
      const phone = await tokenOf(await login(ALICE, PASSWORD, 'Phone'));
      await request('/api/push-token', phone, { token: 'phone' });
      pushes.gone.add('phone');
      await send(computer, 'one');
      await until(() => pushes.sent.length === 1);
      await new Promise((resolve) => setTimeout(resolve, 10));
      await send(computer, 'two');
      await new Promise((resolve) => setTimeout(resolve, 10));
      assert.equal(pushes.sent.length, 1);
    });
  });

  it('streams missed messages, then new ones, to another device', { timeout: 5000 }, async () => {
    const sender = await register();
    const receiver = await tokenOf(await login(ALICE, PASSWORD, 'Laptop'));
    await send(sender, 'old');
    await send(sender, 'missed');
    const [old] = await history(sender);

    const stream = await request(`/api/events?after=${old?.id}`, receiver);
    const reader = (stream.body ?? assert.fail('no body')).pipeThrough(new TextDecoderStream()).getReader();
    let received = '';
    const readUntil = async (text: string): Promise<void> => {
      while (!received.includes(text)) received += (await reader.read()).value ?? assert.fail('stream ended');
    };
    await readUntil('"missed"');
    await send(sender, 'live');
    await readUntil('"live"');
    await readUntil(': heartbeat');
    await reader.cancel();

    assert.ok(!received.includes('"old"'));
  });
});
