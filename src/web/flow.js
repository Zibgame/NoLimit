// Adapted from StarScale's dashboard fluid. Only the heading uses GPU rendering.
(() => {
 const header=document.querySelector(".page-heading");
 const mode=document.querySelector("#effects-mode");
 const reduced=matchMedia("(prefers-reduced-motion: reduce)");
 const canvas=document.createElement("canvas");
 canvas.setAttribute("aria-hidden","true");
 const gl=canvas.getContext("webgl",{antialias:false,alpha:false,depth:false,powerPreference:"low-power"});
 if(!gl)return;
 const fragmentSource=
`
precision highp float;
uniform vec2 u_resolution;
uniform vec2 u_pointer;
uniform float u_strength;
uniform float u_time;
uniform float u_dpr;
uniform vec2 u_click;
uniform float u_age;
uniform float u_end;
uniform vec3 u_blue;
uniform vec3 u_sky;
uniform vec3 u_night;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
  vec2 i = floor(p); vec2 f = fract(p); vec2 u = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x),
             mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}
float fbm(vec2 p) {
  float v = 0.0; float a = 0.55;
  for (int i = 0; i < 4; i++) { v += a * noise(p); p = mat2(1.6, 1.2, -1.2, 1.6) * p + 3.1; a *= 0.5; }
  return v;
}
vec2 swirl(vec2 p, vec2 centre, float amount, float tightness) {
  vec2 d = p - centre;
  float angle = amount * exp(-dot(d, d) * tightness);
  return centre + mat2(cos(angle), sin(angle), -sin(angle), cos(angle)) * d;
}

void main() {
  float aspect = u_resolution.x / u_resolution.y;
  vec2 uv = gl_FragCoord.xy / u_resolution;
  vec2 p = vec2(uv.x * aspect, uv.y);
  p = swirl(p, vec2(u_pointer.x * aspect, u_pointer.y), u_strength * 1.4, 7.0);
  vec2 drop = vec2(u_click.x * aspect, u_click.y);
  float fade = exp(-u_age * 0.9) * smoothstep(0.0, 0.35, u_age) * (1.0 - smoothstep(u_end * 0.65, u_end, u_age));
  p = swirl(p, drop, 3.2 * fade, 4.0 / (1.0 + u_age * 3.0));

  float t = u_time * 0.04;
  vec2 q = vec2(fbm(p * 1.3 + vec2(t, 0.0)), fbm(p * 1.3 + vec2(5.2, -t)));
  float field = fbm(p * 1.6 + q * 2.6 + vec2(t * 0.5, 1.7));
  vec3 color = mix(u_night, u_blue, smoothstep(0.22, 0.62, field));
  color = mix(color, u_sky, smoothstep(0.55, 0.86, field) * smoothstep(0.0, 0.7, uv.x));
  float ink = exp(-pow(length(p - drop) - u_age * 0.45, 2.0) * 40.0) * fade;
  color = mix(color, vec3(0.82, 0.93, 1.0), ink * smoothstep(0.35, 0.75, field));
  color += (hash(floor(gl_FragCoord.xy / u_dpr) + 7.0) - 0.5) * 0.11;
  gl_FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}`;
 const program=gl.createProgram();
 function attach(type,source){
  const shader=gl.createShader(type);
  gl.shaderSource(shader,source);
  gl.compileShader(shader);
  gl.attachShader(program,shader);
  gl.deleteShader(shader);
 }
 attach(gl.VERTEX_SHADER,"attribute vec2 p;void main(){gl_Position=vec4(p,0.,1.);}");
 attach(gl.FRAGMENT_SHADER,fragmentSource);
 gl.linkProgram(program);
 if(!gl.getProgramParameter(program,gl.LINK_STATUS))return;
 gl.useProgram(program);
 gl.bindBuffer(gl.ARRAY_BUFFER,gl.createBuffer());
 gl.bufferData(gl.ARRAY_BUFFER,new Float32Array([-1,-1,3,-1,-1,3]),gl.STATIC_DRAW);
 const pos=gl.getAttribLocation(program,"p");
 gl.enableVertexAttribArray(pos);
 gl.vertexAttribPointer(pos,2,gl.FLOAT,false,0,0);
 const uniform=name=>gl.getUniformLocation(program,"u_"+name);
 const clock=uniform("time"),age=uniform("age");
 gl.uniform3f(uniform("blue"),32/255,71/255,253/255);
 gl.uniform3f(uniform("sky"),113/255,185/255,1);
 gl.uniform3f(uniform("night"),.02,.04,.16);
 gl.uniform1f(uniform("dpr"),1);
 gl.uniform1f(uniform("end"),2.6);
 header.prepend(canvas);
 let timer,visible=true,drop=-10000;
 function draw(){
  clearTimeout(timer);
  canvas.hidden=mode.value==="off";
  if(canvas.hidden||document.hidden||!visible||gl.isContextLost())return;
  const now=performance.now();
  gl.uniform1f(clock,now/1000);
  gl.uniform1f(age,Math.min(3,(now-drop)/1000));
  gl.drawArrays(gl.TRIANGLES,0,3);
  if(!reduced.matches)timer=setTimeout(draw,mode.value==="full"?42:100);
 }
 new ResizeObserver(()=>{
  canvas.width=Math.min(1200,header.clientWidth);
  canvas.height=header.clientHeight;
  gl.viewport(0,0,canvas.width,canvas.height);
  gl.uniform2f(uniform("resolution"),canvas.width,canvas.height);
  draw();
 }).observe(header);
 new IntersectionObserver(([entry])=>{visible=entry.isIntersecting;draw();}).observe(header);
 header.addEventListener("pointerdown",event=>{
  if(reduced.matches)return;
  const rect=header.getBoundingClientRect();
  gl.uniform2f(uniform("click"),(event.clientX-rect.left)/rect.width,1-(event.clientY-rect.top)/rect.height);
  drop=performance.now();
 });
 mode.addEventListener("change",draw);
 reduced.addEventListener("change",draw);
 document.addEventListener("visibilitychange",draw);
})();
