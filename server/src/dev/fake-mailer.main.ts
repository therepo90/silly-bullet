import { z } from 'zod';
import { FakeMailer } from './fake-mailer.ts';

const { MAILER_URL, MAILER_PASSWORD } = z
  .object({ MAILER_URL: z.url({ hostname: /^localhost$/ }), MAILER_PASSWORD: z.string().min(1) })
  .parse(process.env);

const address = await new FakeMailer(MAILER_PASSWORD).start(Number(new URL(MAILER_URL).port));
console.log(`Fake mailer takes mails at ${address}`);
