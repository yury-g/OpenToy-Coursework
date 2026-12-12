from playwright.sync_api import sync_playwright
import sys,pathlib,os,tempfile
d=pathlib.Path(sys.argv[2] if len(sys.argv)>2 else tempfile.mkdtemp())
d.mkdir(exist_ok=True,parents=True)
with sync_playwright() as pw:
 b=pw.chromium.launch(executable_path=os.environ.get('CHROME'),args=['--enable-unsafe-swiftshader','--use-angle=swiftshader'])
 p=b.new_page(viewport={'width':1320,'height':948})
 err=[]
 p.on('response',lambda r:err.append(r.url) if r.status>=400 else None)
 p.on('pageerror',lambda e:err.append(str(e)))
 p.on('console',lambda m:print(m.type,m.text[:200],flush=True) if m.type=='error' else None)
 p.goto(sys.argv[1],wait_until='networkidle')
 p.wait_for_function("document.querySelector('#status').innerText.includes('Drag')")
 p.wait_for_timeout(500)
 def snap(name):p.screenshot(path=d/(name+'.png'))
 snap('open')
 print(p.inner_text('#status'),err,flush=True)
 assert p.locator('canvas').count()==2 and 'Drag' in p.inner_text('#status')
 if p.locator('canvas').count()==2:
  p.click('#close');p.wait_for_function("document.querySelector('#degrees').textContent=='0°'");snap('closed')
  p.click('#empty');p.wait_for_function("document.querySelectorAll('[data-part][aria-pressed=false]').length===5")
  snap('empty')
  p.click('#install');p.wait_for_function("document.querySelectorAll('[data-part][aria-pressed=true]').length===5")
  p.wait_for_function("!document.querySelector('#install').disabled")
  p.click('[data-view=hinge]');p.wait_for_timeout(500);snap('hinge')
  p.click('[data-view=print]');p.wait_for_timeout(500);snap('print')
  assert '98°' in p.locator('.tag').first.inner_text()
  p.click('[data-view=side]');p.click('#future')
  p.click('#play');p.wait_for_timeout(4900)
  assert p.inner_text('#degrees')=='110°'
  p.click('[data-view=top]');snap('top')
  p.click('[data-view=rear]');p.click('#reset')
  def rotations():return p.evaluate("[...document.querySelectorAll('canvas')].map(x=>x.toDataURL())")
  def move():
   p.mouse.move(260,415);p.mouse.down();p.mouse.move(415,470,steps=4);p.mouse.up();p.wait_for_timeout(350)
  a=rotations();move();c=rotations()
  assert a[0]!=c[0] and a[1]!=c[1]
  p.uncheck('#sync');move();a=rotations();assert a[0]!=c[0] and a[1]==c[1]
  p.click('#reset')
  p.click('[data-part=knob1]');p.wait_for_function("!document.querySelector('#install').disabled")
  assert p.locator('[data-part=knob1]').get_attribute('aria-pressed')=='false'
  p.click('summary');p.locator('#loss').fill('.42')
  assert 'binding' in p.inner_text('#scenario')
  p.set_viewport_size({'width':390,'height':850});p.evaluate('scrollTo(0,0)');p.wait_for_timeout(400);snap('mobile')
  assert p.evaluate('document.documentElement.scrollWidth')<=390
  assert not err,err
  print('Controls, orbit linking, sensitivity, mobile PASS',flush=True)
 b.close()
