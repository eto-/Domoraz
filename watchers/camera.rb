#!/usr/bin/env ruby
# Reolink camera detector: receives camera emails over SMTP, checks cameras
# with ping and periodic emails, notifies Telegram when armed.
# Arm handles presence (dnsmasq leases) and modes; it only talks via MQTT
# so it can later move to watchdog.rb unchanged.
require_relative 'common'
require 'socket'
require 'base64'
require 'fileutils'

MODES = %w[auto arm disarm off]

# -- presence and modes: publishes <prefix>/alarm/{armed,mode,presence} --
class Arm
  def initialize(config, leases, prefix, mqtt, tg)
    @t_mode = "#{prefix}/alarm/mode"
    @t_armed = "#{prefix}/alarm/armed"
    @t_presence = "#{prefix}/alarm/presence"
    @phones = config['phones'].transform_keys(&:downcase)
    @lease_time = (config['lease_time'] or 300)
    @away_after = config.fetch('away_after')
    @reminder = (config['reminder'] or 3600)
    @check = (config['lease_check'] or 10)
    @leases, @mqtt, @tg = leases, mqtt, tg
    @mode = 'auto'
    @home = nil
    @armed = nil
    @reminder_time = nil
  end

  def mode_cmd(value)
    if MODES.include? value
      @mode = value
      @mqtt.publish @t_mode, @mode, true
      update
    else
      warn "bad mode #{value}"
    end
  end

  def update
    now = Time.now.to_i
    leases = read_leases @leases
    home = @phones.select { |mac, _| l = leases[mac] and now - (l['expiry'] - @lease_time) < @away_after }.values
    if home != @home
      @mqtt.publish @t_presence, (home.empty? ? 'away' : home.join(',')), true
      if @home
        (home - @home).each { |p| @tg.msg "#{p} arrived home" }
        (@home - home).each { |p| @tg.msg "#{p} left home" }
      end
      @home = home
    end
    armed = (@mode == 'arm' or (@mode == 'auto' and home.empty?))
    if armed != @armed
      @mqtt.publish @t_armed, (armed ? '1' : '0'), true
      if armed
        @tg.msg "Alarm armed (#{@mode == 'arm' ? 'mode arm' : 'nobody home'})"
      else
        @tg.msg "Alarm disarmed (#{@mode == 'auto' ? home.join(', ') + ' home' : 'mode ' + @mode})"
      end
      @armed = armed
    end
    if @mode == 'disarm' and home.empty?
      if @reminder_time.nil? or Time.now - @reminder_time >= @reminder
        @tg.msg "Alarm is disarmed and nobody is home"
        @reminder_time = Time.now
      end
    else
      @reminder_time = nil
    end
  end

  def run
    @mqtt.publish @t_mode, @mode, true
    while true do
      update
      sleep @check
    end
  end
end

class Camera
  def initialize(config, leases, prefix, mqtt, tg)
    @prefix = prefix
    @port = (config['smtp_port'] or 2525)
    @dir = config['snapshots'] or raise "camera snapshots not set"
    @keep_days = (config['keep_days'] or 30)
    @ping_period = (config['ping_period'] or 60)
    @ping_timeout = config.fetch('camera_timeout')
    @email_timeout = config.fetch('email_timeout')
    @email_emergency = config.fetch('email_emergency')
    @alarm_delay = config.fetch('alarm_delay')
    @alarm_subject = Regexp.new(config['alarm_subject'] || 'Detected', Regexp::IGNORECASE)
    @cameras = config['cameras'].select { |_, v| v['enabled'] }
    @leases, @mqtt, @tg = leases, mqtt, tg
    @armed = true                     # fail safe until <prefix>/alarm/armed is received
    @mutex = Mutex.new
    @last_ping = {}
    @last_mail = {}
    @down = {}
    @cameras.each_key { |c| @last_ping[c] = @last_mail[c] = Time.now }
    FileUtils.mkdir_p @dir
  end

  def armed=(value)
    @armed = (value == '1')
  end

  # -- smtp --
  def session(c)
    ip = c.peeraddr[3]
    c.write "220 camera ESMTP\r\n"
    while (line = c.gets)
      cmd = line.strip
      case cmd.upcase
      when /^(EHLO|HELO)/
        c.write "250-camera\r\n250-AUTH PLAIN LOGIN\r\n250 8BITMIME\r\n"
      when /^AUTH LOGIN/
        (c.write "334 VXNlcm5hbWU6\r\n"; c.gets) if cmd.split.size == 2
        c.write "334 UGFzc3dvcmQ6\r\n"; c.gets
        c.write "235 ok\r\n"
      when /^AUTH PLAIN$/
        c.write "334 \r\n"; c.gets
        c.write "235 ok\r\n"
      when /^AUTH PLAIN /, /^MAIL FROM:/, /^RCPT TO:/, 'RSET', 'NOOP'
        c.write "250 ok\r\n"
      when 'DATA'
        c.write "354 go\r\n"
        data = +''
        while (l = c.gets) and l != ".\r\n" and l != ".\n"
          data << (l.start_with?('..') ? l[1..] : l)
        end
        c.write "250 ok\r\n"
        mail ip, data
      when 'QUIT'
        c.write "221 bye\r\n"
        break
      else
        warn "#{ip} unknown smtp command: #{cmd}"
        c.write "502 not implemented\r\n"
      end
    end
  rescue => e
    warn "#{ip} smtp error: #{e}"
  ensure
    c.close
  end

  def subject(data)
    s = data[/^Subject:\s*(.*)$/i, 1].to_s.strip
    s.gsub(/=\?[^?]+\?([BbQq])\?([^?]*)\?=/) { $1.upcase == 'B' ? Base64.decode64($2) : $2.tr('_', ' ').unpack1('M') }.force_encoding('UTF-8')
  end

  def jpeg(data)
    boundary = data[/boundary="?([^";\r\n]+)/i, 1] or return nil
    data.split("--#{boundary}").each do |part|
      head, body = part.split(/\r?\n\r?\n/, 2)
      return Base64.decode64(body) if body and head =~ /filename="?[^";\r\n]+\.jpe?g/i and head =~ /base64/i
    end
    nil
  end

  # value of "Alarm Event:" in the text/plain part
  def alarm_event(data)
    boundary = data[/boundary="?([^";\r\n]+)/i, 1] or return nil
    data.split("--#{boundary}").each do |part|
      head, body = part.split(/\r?\n\r?\n/, 2)
      next unless body and head =~ %r{text/plain}i
      text = head =~ /base64/i ? Base64.decode64(body) : body
      return text[/Alarm Event:\s*(.*)$/, 1]&.strip
    end
    nil
  end

  def mail(ip, data)
    cam = read_leases(@leases).values.find { |l| l['ip'] == ip }&.fetch('host')
    unless cam and @cameras[cam]
      warn "mail from unknown camera #{ip} (#{cam}) ignored"
      return
    end
    @mutex.synchronize { @last_mail[cam] = Time.now }
    subj = subject data
    img = jpeg data
    now = Time.now
    if subj =~ @alarm_subject
      event = alarm_event(data)
      warn "#{cam} alarm email: subject=#{subj} event=#{event}"
      return unless @cameras[cam]['alarm']
      file = img ? File.join(@dir, "#{cam}-#{now.strftime('%Y%m%d-%H%M%S')}.jpg") : nil
      File.binwrite file, img if file
      @mqtt.publish "#{@prefix}/camera/#{cam}/motion", { 'time' => now.to_i, 'file' => file }.to_json
      if @armed                       # entry delay: drop it if disarmed meanwhile (phone back on wifi)
        Thread.new do
          sleep @alarm_delay
          if @armed
            @tg.msg("🚨 #{cam} #{event} #{now.strftime('%H:%M:%S')}", file, 'urgent')
          else
            warn "#{cam} alarm at #{now.strftime('%H:%M:%S')} (#{event}) dropped: disarmed during entry delay"
          end
        end
      end
    else
      File.binwrite File.join(@dir, "#{cam}-scheduled.jpg"), img if img
    end
  end

  def smtp
    server = TCPServer.new('0.0.0.0', @port)
    loop { Thread.new(server.accept) { |c| session c } }
  end

  # -- checks --
  # Telegram after timeout; Pushover too when armed: at once for ping (camera off the
  # network may be sabotage), after the longer emergency timeout for email
  def check(cam, kind, last, timeout, emergency = nil)
    key = "#{cam} #{kind}"
    dt = Time.now - last
    if dt > timeout
      @tg.msg "#{cam}: no #{kind} since #{dt.pretty_dt}", nil, (kind == 'ping' && @armed ? 'urgent' : nil) unless @down[key]
      @down[key] = true
      if emergency and @armed and dt > emergency and not @down["#{key} emergency"]
        @tg.msg "#{cam}: no #{kind} since #{dt.pretty_dt}", nil, 'urgent'
        @down["#{key} emergency"] = true
      end
    elsif @down.delete key
      @down.delete "#{key} emergency"
      @tg.msg "#{cam}: #{kind} recovered"
    end
  end

  def checker
    while true do
      leases = read_leases @leases
      @cameras.each_key do |cam|
        l = leases.values.find { |x| x['host'] == cam }
        @last_ping[cam] = Time.now if l and system('ping', '-c', '1', '-W', '2', l['ip'], out: File::NULL, err: File::NULL)
        check cam, 'ping', @last_ping[cam], @ping_timeout
        check cam, 'email', @mutex.synchronize { @last_mail[cam] }, @email_timeout, @email_emergency
      end
      @mqtt.publish "#{@prefix}/camera/heartbeat", Time.now.to_i.to_s
      sleep @ping_period
    end
  end

  def cleaner
    while true do
      Dir.glob(File.join(@dir, '*-*-*.jpg')).each { |f| File.delete f if Time.now - File.mtime(f) > @keep_days * 86400 }
      sleep 3600
    end
  end

  def run
    Thread.new { smtp }
    Thread.new { checker }
    cleaner
  end
end

class Job
  def initialize(file)
    @file = file
    config = load_config @file
    @mqtt = mqtt_connect config
    leases = config['dnsmasq_leases'] or raise "dnsmasq_leases not set"
    prefix = config['mqtt_prefix'] or raise "mqtt_prefix not set"
    @t_armed = "#{prefix}/alarm/armed"
    @t_mode_cmd = "#{prefix}/alarm/cmd/mode"

    @tg = Notifier.new config, 1
    @arm = (config['arm'] and config['arm']['enabled']) ? Arm.new(config['arm'], leases, prefix, @mqtt, @tg) : nil
    @camera = Camera.new(config['camera'], leases, prefix, @mqtt, @tg)
  end

  def listener
    @mqtt.subscribe @t_armed
    @mqtt.subscribe @t_mode_cmd if @arm
    while true do
      topic, value = @mqtt.get
      case topic
      when @t_armed then @camera.armed = value
      when @t_mode_cmd then @arm.mode_cmd value.strip
      end
    end
  end

  def run
    threads = []
    threads << Thread.new { listener }
    threads << Thread.new { @arm.run } if @arm
    threads << Thread.new { @camera.run }
    threads << Thread.new { Watcher.new(@file, @tg).run }
    @tg.msg "camera detector started with #{@file} config"
    threads.each(&:join)
  end
end

Job.new(ARGV[0]).run
