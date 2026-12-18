export interface Mail {
  readonly to: string;
  readonly subject: string;
  readonly html: string;
}

export interface Mailer {
  /** Rejects when the mail was not accepted for sending. */
  send(mail: Mail): Promise<void>;
}
