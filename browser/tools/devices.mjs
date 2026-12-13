// Run only in an operator shell. Never put the admin URL in the service environment.
import pg from 'pg';
import {issue, revokeAll, erase, RequestError} from '../reports.mjs';

const [verb, name, ...extra] = process.argv.slice(2);
if (!process.env.HUB_ADMIN_URL || !['create', 'link', 'revoke', 'erase'].includes(verb) || !name ||
    (verb==='erase' ? extra.length!==1||extra[0]!=='--confirm' : extra.length)) {
  console.error('Set HUB_ADMIN_URL and run node tools/devices.mjs create|link|revoke NAME or erase NAME --confirm');
  process.exit(2);
}
const client = new pg.Client({
  connectionString: process.env.HUB_ADMIN_URL, connectionTimeoutMillis: 4000, statement_timeout: 5000
});
const db = {
  async transaction(fn) {
    await client.query('BEGIN');
    try {
      const answer = await fn(client);
      await client.query('COMMIT');
      return answer;
    } catch (e) {
      await client.query('ROLLBACK');
      throw e;
    }
  }
};
try {
  await client.connect();
  if (verb === 'erase') {
    await erase(db, name);
    console.log('Profile, devices and personal stats erased. Hosted history anonymized.');
  } else if (verb === 'revoke') {
    await revokeAll(db, name);
    console.log('Profile unlisted. All devices and outstanding codes revoked.');
  } else {
    const code = await issue(db, name, verb === 'link',true);
    console.error('One use only. Share privately. Expires in ten minutes.');
    console.log(code);
  }
} catch (e) {
  console.error(e instanceof RequestError ? e.message : 'Device operation failed. Check the operator connection and access.');
  process.exitCode = 1;
} finally {
  await client.end();
}
