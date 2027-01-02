#!/usr/bin/env ruby
# JavaScript engine: runs small scripts, received over MQTT, which can only use
# the functions defined here (MQTT and Timer have the same syntax of the Shelly ones).
# Commands on <prefix>/script/cmd/: put/<name>, get/<name>, start/<name>,
# stop/<name>, delete/<name>, refresh
require_relative 'common'
require 'quickjs'
require 'fileutils'

def now
  Process.clock_gettime(Process::CLOCK_MONOTONIC)
end

# -- one script: its VM, subscriptions and timers; no thread of its own --
class Script
  MEMORY = 16 * 1024 * 1024

  # the callbacks stay in the VM, ruby knows only topics and timer ids
  PRELUDE = <<~JS
    const MQTT = {
      callbacks: {},
      subscribe: function(topic, callback, data) { MQTT.callbacks[topic] = [callback, data]; _subscribe(String(topic)); },
      unsubscribe: function(topic) { delete MQTT.callbacks[topic]; _unsubscribe(String(topic)); },
      publish: function(topic, message, qos, retain) { _publish(String(topic), String(message), !!retain); }
    };
    const Timer = {
      callbacks: {}, last: 0,
      set: function(ms, repeat, callback, data) { let id = ++Timer.last; Timer.callbacks[id] = [callback, data]; _timer(id, Number(ms), !!repeat); return id; },
      clear: function(id) { delete Timer.callbacks[id]; _clear(Number(id)); }
    };
    function _message(filter, topic, message) { let c = MQTT.callbacks[filter]; c[0](topic, message, c[1]); }
    function _expired(id, repeat) { let c = Timer.callbacks[id]; if (!repeat) delete Timer.callbacks[id]; c[0](c[1]); }
  JS

  attr_reader :state

  def initialize(name, job, timeout)
    @name, @job, @timeout = name, job, timeout
    @state = 'stopped'
    @status = ''
    clear
  end

  def clear
    @filters = []
    @timers = {}                      # id => { time, ms, repeat }
    @vm.dispose! if @vm
    @vm = nil
  end

  def start(source)
    clear
    @state = 'running'
    @status = ''
    guard do
      @vm = Quickjs::VM.new(timeout_msec: @timeout, memory_limit: MEMORY)
      define
      @vm.eval_code PRELUDE
      @vm.eval_code source, filename: "#{@name}.js"
    end
  end

  def stop
    clear
    @state = 'stopped'
    @status = ''
  end

  # all what a script can do
  def define
    @vm.define_function('_subscribe') { |filter| @filters |= [filter]; nil }
    @vm.define_function('_unsubscribe') { |filter| @filters.delete filter; nil }
    @vm.define_function('_publish') { |topic, message, retain| @job.publish topic, message, retain; nil }
    @vm.define_function('_timer') { |id, ms, repeat| @timers[id] = { 'time' => now + ms / 1000.0, 'ms' => ms, 'repeat' => repeat }; nil }
    @vm.define_function('_clear') { |id| @timers.delete id; nil }
    @vm.define_function('value') { |topic| @job.value topic }
    @vm.define_function('age') { |topic| @job.age topic }
    @vm.define_function('status') { |text| @status = text.to_s; nil }
    @vm.define_function('print') { |*args| @job.log @name, args.join(' '); nil }
    @vm.define_function('notify') { |text| @job.notify @name, text.to_s; nil }
  end

  # an error stops the script, and only it
  def guard
    yield
  rescue => e
    clear
    @state = 'error'
    @status = ([e.message] + (e.backtrace or []).grep(/#{@name}\.js/).first(1)).join(' ')
    @job.log @name, "error: #{@status}"
    @job.notify @name, "error: #{@status}"
  end

  def match?(filter, topic)
    f, t = filter.split('/', -1), topic.split('/', -1)
    f.each_with_index do |x, i|
      return true if x == '#'
      return false if i >= t.size or (x != '+' and x != t[i])
    end
    f.size == t.size
  end

  def message(topic, value)
    @filters.select { |f| match? f, topic }.each do |f|
      guard { @vm.call '_message', f, topic, value } if @filters.include? f
    end
  end

  def expire
    @timers.select { |_, t| now >= t['time'] }.each do |id, t|
      next unless @timers[id].equal? t   # cleared by a previous callback
      t['repeat'] ? t['time'] = now + t['ms'] / 1000.0 : @timers.delete(id)
      guard { @vm.call '_expired', id, t['repeat'] }
    end
  end

  def to_s
    "#{@name} #{@state}" + (@status.empty? ? '' : ": #{@status}")
  end
end

class Job
  def initialize(file)
    @file = file
    config = load_config @file
    sc = config['script'] or raise "script section not set"
    prefix = config['mqtt_prefix'] or raise "mqtt_prefix not set"
    @base = "#{prefix}/script"
    @dir = (sc['dir'] or 'scripts')
    @timeout = (sc['timeout'] or 200)  # ms, for each callback
    @period = (sc['period'] or 600)
    @paths = [(sc['mqtt_path'] or "#{prefix}/#"), "#{@base}/cmd/#"].flatten
    @mqtt = mqtt_connect config.merge(sc.slice('mqtt_server'))
    @tg = Notifier.new config

    @mutex = Mutex.new                # a single callback at a time
    @values = {}                      # topic => [value, time]
    @scripts = {}
    FileUtils.mkdir_p @dir
  end

  # -- used by the scripts --
  def publish(topic, message, retain)
    raise "bad topic #{topic}" if topic.empty? or topic =~ /[+#\0]/
    raise "topic #{topic} not allowed" if topic.start_with? "#{@base}/"
    @mqtt.publish topic, message, retain
  end

  def value(topic)
    v = @values[topic] or return nil
    Float(v[0], exception: false) or v[0]
  end

  # a retained message has unknown age
  def age(topic)
    v = @values[topic]
    (v and v[1]) ? now - v[1] : Float::INFINITY
  end

  def log(name, text)
    warn "#{name}: #{text}"
    @mqtt.publish "#{@base}/log", "#{name}: #{text}"
  end

  def notify(name, text)
    @tg.msg "script #{name}: #{text}"
  end

  # -- storage: <name>.js, with an empty <name>.stop when stopped by command --
  def path(name, ext = 'js')
    File.join @dir, "#{name}.#{ext}"
  end

  def start(name)
    FileUtils.rm_f path(name, 'stop')
    @scripts[name].start File.read(path(name), encoding: 'UTF-8')
  end

  def load
    Dir.glob(File.join(@dir, '*.js')).sort.each do |f|
      name = File.basename f, '.js'
      @scripts[name] = Script.new name, self, @timeout
      start name unless File.exist? path(name, 'stop')
    end
  end

  # -- commands --
  def put(name, source)
    source = source.dup.force_encoding 'UTF-8'
    raise "source is not UTF-8" unless source.valid_encoding?
    raise "empty source" if ['', 'null'].include? source.strip   # mqtt clients may send null for no payload
    Quickjs.compile source, filename: "#{name}.js"   # with a syntax error the old version stays
    File.write path(name, 'tmp'), source
    File.rename path(name, 'tmp'), path(name)
    @scripts[name] ||= Script.new name, self, @timeout
    start name
  end

  def command(cmd, name, value)
    return state if cmd == 'refresh'
    raise "bad name" unless name =~ /\A[\w-]+\z/
    return put(name, value) if cmd == 'put'
    raise "unknown script" unless @scripts[name]
    case cmd
    when 'get' then @mqtt.publish "#{@base}/source/#{name}", File.read(path(name))
    when 'start' then start name
    when 'stop'
      FileUtils.touch path(name, 'stop')
      @scripts[name].stop
    when 'delete'
      @scripts.delete(name).stop
      FileUtils.rm_f [path(name), path(name, 'stop')]
    else raise "unknown command"
    end
  rescue => e
    log name, "#{cmd} failed: #{([e.message] + (e.backtrace or []).grep(/^at .*\.js/).first(1)).join(' ')}"
  end

  # all the scripts in a single message
  def state
    @mqtt.publish "#{@base}/state", (@scripts.empty? ? 'no scripts' : @scripts.sort.map { |_, s| s.to_s }.join("\n"))
    @state_time = now
  end

  # -- running --
  def listener
    while true do
      packet = @mqtt.get_packet
      topic, value = packet.topic, packet.payload.dup.force_encoding('UTF-8').scrub
      @mutex.synchronize do
        if topic.start_with? "#{@base}/"
          cmd, name = topic.delete_prefix("#{@base}/cmd/").split('/', 2)
          command cmd, name, packet.payload if topic.start_with? "#{@base}/cmd/" and not packet.retain
        else
          @values[topic] = [value, (packet.retain ? nil : now)]
          @scripts.values.each { |s| s.message topic, value }
        end
      end
    end
  end

  def timer
    while true do
      @mutex.synchronize do
        @scripts.values.each(&:expire)
        state if now - @state_time >= @period
      end
      sleep 0.1
    end
  end

  def run
    @mutex.synchronize { load }
    @state_time = now
    @paths.uniq.each { |p| @mqtt.subscribe p }
    threads = []
    threads << Thread.new { listener }
    threads << Thread.new { timer }
    threads << Thread.new { Watcher.new(@file, @tg).run }
    @tg.msg "script engine started with #{@file} config"
    threads.each(&:join)
  end
end

Job.new(ARGV[0]).run
