#!/usr/bin/env ruby
require_relative 'common'

class Hash
  def to_path
    "#{self['name']}@#{self['key']}"
  end
end


class Job
  def initialize(file)
    @file = file
    config = load_config @file

    @mqtt = mqtt_connect config
    wd = (config['watchdog'] or config)

    paths = (wd['mqtt_path'] or (config['mqtt_prefix'] and config['mqtt_prefix'] + '/#')) or raise "mqtt_path or mqtt_prefix not set"
    paths = [paths] if paths.is_a? String
    paths.each { |x| @mqtt.subscribe x }

    @tg = Notifier.new config

    if (wd['heartbeat'] and wd['heartbeat']['enabled'])
      @beat_url = URI(wd['heartbeat']['url'])
      @beat_period = (wd['heartbeat']['period'] or 200)
    else
      @beat_url = nil
    end

    @checks = wd['devices'].map do |x|
      if x.keys.include? 'include'
        incl = wd['includes'][x['include']]
        x['monitor'] += incl['monitor'] if x['monitor'] and x['monitor'].length > 0
        x.merge! incl.select { |k,_| not x.has_key? k }
      end
      if x['enabled'] and x['monitor'] and x['monitor'].length > 0
        x['monitor'].map do |j|
          j.inject({ 'name' => x['name'], 'emergency' => x['emergency'], 'repeat' => x['repeat'], 'last_time' => Time.now, 'ok' => true }) do |new, (name, value)| # 'value' => nil, 'alarm_time' => nil
            new[name] = value                                                       # deep-copy the hashes
            new
          end
        end
      end
    end

    @checks = @checks.flatten.compact
    raise "no checks" if @checks.empty?

    @threads = []
    @mutex = Mutex.new

    @ok_imm = @ok_delay = true
    @shyness = (wd['shyness'] or 1)
    @repeat = (wd['repeat'] or 3600)
  end

  # -- listening --
  def listen
    path, value = @mqtt.get
    value = (value =~ /^((\+|-)?\d*\.?\d+)([eE](\+|-)?\d+)?$/) ? value.to_f : nil
    @ok_imm = true
    @checks.each do |x|
      next unless path =~ /#{x['name']}.*#{x['key']}(\/|$)/
      status = true

      if x['operator'] and x['limit'] and value
        @mutex.synchronize { x['value'] = value }
        status = value.send(x['operator'], x['limit'])
        unless status or x['timeout']
          @mutex.synchronize do
            @ok_imm = false
            if x['alarm_time'].nil? or Time.now - x['alarm_time'] > (x['repeat'] or @repeat)
              @tg.msg x.to_path + ":#{value} is in alarm", nil, (x['emergency'] ? 'urgent' : nil)
              x['alarm_time'] = Time.now
            end
          end
        end
      end

      if status
        @tg.msg x.to_path + " recovered", nil, (x['emergency'] ? 'default' : nil) if x['alarm_time']
        @mutex.synchronize do
          x['last_time'] = Time.now
          x['alarm_time'] = nil
        end
      end
    end
  end

  def listener
    listen while true
  end

  # -- checking --
  def check
    @mutex.synchronize do
      @ok_delay = true
      @checks.each do |x|
        next unless x['timeout']
        dt = Time.now - x['last_time']
        if dt > x['timeout']
          @ok_delay = false
          if x['alarm_time'].nil? or Time.now - x['alarm_time'] > x['timeout'] * @shyness
            if x['operator']
              @tg.msg x.to_path + " is not valid (#{x['value'] or 'missing'}) since #{dt.pretty_dt}", nil, (x['emergency'] ? 'urgent' : nil)
            else
              @tg.msg x.to_path + " is missing since #{dt.pretty_dt}", nil, (x['emergency'] ? 'urgent' : nil)
            end
            x['alarm_time'] = Time.now
          end
        end
      end
    end
  end

  def checker
    while true do
      check
      sleep 11
    end
  end

  # -- hearthbeating --
  def beat
    Net::HTTP.get @beat_url #if @mutex.synchronize { @ok_imm and @ok_delay }
  end

  def beater
    while @beat_url do
      beat
      sleep @beat_period
    end
  end

  # -- running --
  def run
    @threads << Thread.new { listener }
    @threads << Thread.new { checker }
    @threads << Thread.new { beater }
    @threads << Thread.new { Watcher.new(@file, @tg).run }

    @tg.msg "mqtt monitor started with #{@file} config"
  end

  def join
    @threads.each(&:join)
    @mqtt.disconnect
  end
end

j = Job.new ARGV[0]
j.run
j.join
