const { chromium }=require('playwright');
const { spawn }=require('child_process');
const path=require('node:path');
(async()=>{
  const browser=await chromium.launch({executablePath:process.env.CHROME_PATH || '/usr/bin/chromium',headless:true});
  try {
    const page=await browser.newPage(); page.on('pageerror',e=>console.error('browser error:',e.message)); page.on('console',m=>console.log('browser:',m.text()));
    await page.goto('http://127.0.0.1:3968/'); await page.getByText('listening').waitFor({timeout:15000});
    const child=spawn(process.env.PEER_TRIAL || path.join(__dirname,'build/peer_trial'),[],{env:process.env});
    let logs=''; child.stdout.on('data',d=>logs+=d); child.stderr.on('data',d=>logs+=d);
    const exit=await new Promise((resolve,reject)=>{child.on('error',reject);child.on('exit',resolve);});
    console.log(logs.trim());
    if(exit!==0) throw new Error('native peer exit '+exit);
    const state=await page.locator('#state').textContent(); console.log('browser state:',state);
    if(state!=='received-both') throw new Error('browser did not receive both messages');
  } finally {await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
