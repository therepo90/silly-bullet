import assert from 'node:assert/strict';
import { describe, it } from 'node:test';
import { ConfigLoader } from './config-loader.ts';

const ENVIRONMENT = {
  DATABASE_URL: 'postgres://db',
  ALLOWED_EMAILS: ' Alice@Example.com, bob@example.com ',
  MAILER_URL: 'https://mailer.example.com/send',
  MAILER_PASSWORD: 'secret',
  UPLOAD_API_URL: 'https://files.example.com/',
  UPLOAD_API_CLIENT_ID: 'client',
  UPLOAD_API_JWT_SECRET: 'secret',
};

describe('ConfigLoader', () => {
  it('normalises addresses and e-mails', () => {
    const config = ConfigLoader.load(ENVIRONMENT);
    assert.equal(config.uploadApi.url, 'https://files.example.com');
    assert.deepEqual(config.allowedEmails, ['alice@example.com', 'bob@example.com']);
  });

  it('reads the Firebase account, which may be missing', () => {
    const account = JSON.stringify({ project_id: 'p', client_email: 'c', private_key: 'k' });
    const encoded = Buffer.from(account).toString('base64');
    assert.deepEqual(ConfigLoader.load({ ...ENVIRONMENT, FIREBASE_SERVICE_ACCOUNT: encoded }).firebase, {
      projectId: 'p',
      clientEmail: 'c',
      privateKey: 'k',
    });
    assert.equal(ConfigLoader.load(ENVIRONMENT).firebase, undefined);
  });

  const invalid = {
    'a missing list of allowed e-mails': { ALLOWED_EMAILS: undefined },
    'an empty list of allowed e-mails': { ALLOWED_EMAILS: ' , ' },
    'plain http to a public upload-api': { UPLOAD_API_URL: 'http://files.example.com' },
    'a schema name that is not a plain identifier': { DATABASE_SCHEMA: 'a; drop table users' },
    'a broken Firebase account': { FIREBASE_SERVICE_ACCOUNT: 'bm90IGpzb24=' },
    'plain http to a public mailer': { MAILER_URL: 'http://mailer.example.com' },
  };
  for (const [name, change] of Object.entries(invalid)) {
    it(`refuses ${name}`, () => {
      assert.throws(() => ConfigLoader.load({ ...ENVIRONMENT, ...change }), /Invalid configuration/);
    });
  }
});
