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

  const invalid = {
    'a missing list of allowed e-mails': { ALLOWED_EMAILS: undefined },
    'an empty list of allowed e-mails': { ALLOWED_EMAILS: ' , ' },
    'plain http to a public upload-api': { UPLOAD_API_URL: 'http://files.example.com' },
    'a schema name that is not a plain identifier': { DATABASE_SCHEMA: 'a; drop table users' },
    'plain http to a public mailer': { MAILER_URL: 'http://mailer.example.com' },
  };
  for (const [name, change] of Object.entries(invalid)) {
    it(`refuses ${name}`, () => {
      assert.throws(() => ConfigLoader.load({ ...ENVIRONMENT, ...change }), /Invalid configuration/);
    });
  }
});
